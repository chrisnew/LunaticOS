package whistler

import (
	"encoding/binary"
	"fmt"
	"strings"
)

// Convert makes a visual style of format 3, which XP's Display Properties and
// Wine's uxtheme read, of Whistler's of format 2 (build 2296's Professional).
// The two have the same resources; what differs is
//   - the version number;
//   - the window frame: one image with the client area in it (Window.Frame)
//     instead of a caption and three borders;
//   - the caption buttons: placed by the style, in images as high as the
//     caption, instead of by SM_CYSIZE;
//   - the numbers of the strings with its name and description;
//   - a few properties that have another name, or that Luna gives and
//     Professional leaves to the system;
//   - the Start menu's two columns, which only XP's styles describe
//     (startpanel.go).
func Convert(data []byte) ([]byte, error) {
	list, err := readResources(data)
	if err != nil {
		return nil, err
	}
	s := &style{list: list}
	version := s.find("PACKTHEM_VERSION", id{ID: 1})
	switch {
	case version == nil || len(version.Data) != 2:
		return nil, fmt.Errorf("not a visual style: it has no format version")
	case version.Data[0] == 3:
		return nil, fmt.Errorf("this visual style has XP's format already: nothing to convert")
	case version.Data[0] != 2 || version.Data[1] != 0:
		return nil, fmt.Errorf("visual style format %d is not Whistler 2296's (2)", binary.LittleEndian.Uint16(version.Data))
	}
	version.Data = []byte{3, 0}

	ini := s.find("TEXTFILE", id{Name: "DEFAULT_INI"})
	if ini == nil {
		return nil, fmt.Errorf("the visual style lacks DEFAULT_INI: not Whistler 2296's Professional")
	}
	if err := s.frame("FRAMEZBLUE_BMP", "FRAME", 22, 4); err != nil {
		return nil, err
	}
	if err := s.frame("TOOLFRAMEBLUE_BMP", "SMALLFRAME", 16, 3); err != nil {
		return nil, err
	}
	for _, name := range []string{"CLOSEBLUE_BMP", "MAXIMIZEBLUE_BMP", "MINIMIZEBLUE_BMP", "RESTOREBLUE_BMP", "HELPBLUE_BMP"} {
		if err := s.captionButton(name); err != nil {
			return nil, err
		}
	}
	text, err := convertINI(fromUTF16(ini.Data))
	if err != nil {
		return nil, err
	}
	ini.Data = utf16le(text + strings.Join(s.startPanel(ini.Lang), "\r\n"))
	s.moveStrings()
	return writeResources(append(s.list, s.added...)), nil
}

const rtString = 6

// moveStrings puts the style's name, tooltip, company and so on where XP's
// themeui.dll looks for them, from 5000 on: Whistler has them from 6000 on, and
// its fonts at 5000 (the Appearance page then called the style "tahoma, 8").
func (s *style) moveStrings() {
	const wanted, whistler, last = 5000, 6000, 6007
	texts := map[uint32][]byte{} // UTF-16, by string ID
	lang := uint32(0)
	var rest []resource
	for _, r := range s.list {
		if r.Type != (id{ID: rtString}) {
			rest = append(rest, r)
			continue
		}
		lang = r.Lang
		for i, at := uint32(0), 0; i < 16 && at+2 <= len(r.Data); i++ {
			end := at + 2 + 2*int(binary.LittleEndian.Uint16(r.Data[at:]))
			if end > len(r.Data) {
				break
			}
			if end > at+2 {
				texts[(r.Name.ID-1)*16+i] = r.Data[at+2 : end]
			}
			at = end
		}
	}
	if texts[whistler] == nil {
		return
	}
	for n := uint32(wanted); n < whistler; n++ {
		delete(texts, n)
	}
	for n := uint32(whistler); n <= last; n++ {
		if text, ok := texts[n]; ok {
			texts[n-whistler+wanted] = text
			delete(texts, n)
		}
	}
	blocks := map[uint32]bool{}
	for n := range texts {
		blocks[n/16] = true
	}
	for block := range blocks {
		var data []byte
		for i := uint32(0); i < 16; i++ {
			text := texts[block*16+i]
			data = append(binary.LittleEndian.AppendUint16(data, uint16(len(text)/2)), text...)
		}
		rest = append(rest, resource{id{ID: rtString}, id{ID: block + 1}, lang, data})
	}
	s.list = rest
}

type style struct{ list, added []resource }

func (s *style) find(kind string, name id) *resource {
	want := id{Name: kind}
	if kind == "" {
		want = id{ID: rtBitmap}
	}
	for i := range s.list {
		if s.list[i].Type == want && s.list[i].Name == name {
			return &s.list[i]
		}
	}
	return nil
}

func (s *style) bitmap(name string) (*resource, *dib, error) {
	r := s.find("", id{Name: name})
	if r == nil {
		return nil, nil, fmt.Errorf("the visual style lacks %s: not Whistler 2296's Professional", name)
	}
	d, err := parseDIB(r.Data)
	if err != nil {
		return nil, nil, fmt.Errorf("%s: %v", name, err)
	}
	return r, d, nil
}

// states is how many states (active, inactive, disabled) a frame's image has.
const states = 3

// frame cuts the frame image SOURCE, whose client area begins TOP rows down
// and BORDER pixels in, into a caption and the left, right and bottom border.
func (s *style) frame(source, prefix string, top, border int) error {
	r, d, err := s.bitmap(source)
	if err != nil {
		return err
	}
	w, h := d.width/states, d.height
	if w <= 2*border || h <= top+border {
		return fmt.Errorf("%s: %dx%d is too small for a window frame", source, d.width, d.height)
	}
	for _, part := range []struct {
		name           string
		x0, y0, x1, y1 int
	}{
		{"CAPTION", 0, 0, w, top}, {"LEFT", 0, top, border, h - border},
		{"RIGHT", w - border, top, w, h - border}, {"BOTTOM", 0, h - border, w, h},
	} {
		s.added = append(s.added, resource{r.Type, id{Name: prefix + part.name + "_BMP"}, r.Lang,
			d.cut(states, part.x0, part.y0, part.x1, part.y1)})
	}
	return nil
}

// captionButton takes the rows of the caption above and below a caption
// button's 17x17 pixels off its image. Wine draws the buttons square.
func (s *style) captionButton(name string) error {
	const count, size, above = 12, 17, 2
	r, d, err := s.bitmap(name)
	if err != nil {
		return err
	}
	if d.width != count*size || d.height < above+size {
		return fmt.Errorf("%s: %dx%d is not a caption button's image", name, d.width, d.height)
	}
	r.Data = d.cut(1, 0, above, d.width, above+size)
	return nil
}

// dib is an uncompressed bottom-up bitmap of a byte or more per pixel.
type dib struct {
	head          []byte // the header and the palette
	pixels        []byte
	width, height int
	bytes, stride int
}

func parseDIB(data []byte) (*dib, error) {
	le := binary.LittleEndian
	if len(data) < 40 || le.Uint32(data) != 40 {
		return nil, fmt.Errorf("not a bitmap")
	}
	width, height := int32(le.Uint32(data[4:])), int32(le.Uint32(data[8:]))
	depth, compression, colors := int(le.Uint16(data[14:])), le.Uint32(data[16:]), le.Uint32(data[32:])
	if width <= 0 || height <= 0 || width > 4096 || height > 4096 || compression != 0 ||
		depth != 8 && depth != 24 && depth != 32 || colors > 256 {
		return nil, fmt.Errorf("a bitmap of a kind that is not supported (%d bits, compression %d)", depth, compression)
	}
	if depth == 8 && colors == 0 {
		colors = 256
	}
	d := &dib{width: int(width), height: int(height), bytes: depth / 8}
	d.stride = align(d.width*d.bytes, 4)
	start := 40 + 4*int(colors)
	if len(data) < start+d.stride*d.height {
		return nil, fmt.Errorf("a bitmap that ends too early")
	}
	d.head, d.pixels = data[:start], data[start:]
	return d, nil
}

// cut is the bitmap of the rectangle (X0,Y0)-(X1,Y1) of each of the COUNT
// images that stand side by side in d, again side by side.
func (d *dib) cut(count, x0, y0, x1, y1 int) []byte {
	le := binary.LittleEndian
	width, height := count*(x1-x0), y1-y0
	stride := align(width*d.bytes, 4)
	out := append([]byte(nil), d.head...)
	le.PutUint32(out[4:], uint32(width))
	le.PutUint32(out[8:], uint32(height))
	le.PutUint32(out[20:], uint32(stride*height))
	for y := y1 - 1; y >= y0; y-- { // bottom-up
		row := d.pixels[(d.height-1-y)*d.stride:]
		line := make([]byte, 0, stride)
		for i := 0; i < count; i++ {
			left := i * (d.width / count)
			line = append(line, row[(left+x0)*d.bytes:(left+x1)*d.bytes]...)
		}
		out = append(out, append(line, make([]byte, stride-len(line))...)...)
	}
	return out
}

// Colors that Professional leaves to the system. Wine keeps the previous
// style's then, so they are given: Professional's own greys (its disabled
// text, light and dark fills), black and white.
var colors = []string{
	"CaptionText = 255 255 255", "HighlightText = 255 255 255", "MenuHilight = 49 106 197",
	"BtnShadow = 161 161 146", "GrayText = 161 161 146", "BtnHighlight = 255 255 255",
	"DkShadow3d = 100 100 100", "Light3d = 244 244 240",
	"BtnText = 0 0 0", "WindowText = 0 0 0", "MenuText = 0 0 0",
}

// The caption's height: Wine's buttons are 4 pixels less (themed_caption_geometry),
// so 21 gives their images' 17. Whistler's own caption is three pixels lower.
var sizes = []string{"CaptionBarHeight = 21", "SMCaptionBarHeight = 17", "SMCaptionBarWidth = 17"}

func frameSections(small, image, caption, bottom string) []string {
	var out []string
	add := func(section, file, margins string, more ...string) {
		out = append(out, "[Window."+small+section+"]", "BgType = ImageFile", "ImageFile = "+image+file+".bmp",
			"SizingMargins = "+margins, "SizingType = stretch", "ImageCount = 3")
		out = append(append(out, more...), "")
	}
	add("Caption", "Caption", caption, "Font = Tahoma, 8, bold", "TextColor = 255 255 255",
		"CaptionMargins = 10, 3, 4, 2", "ContentAlignment = left")
	add("FrameLeft", "Left", "0, 0, 0, 0")
	add("FrameRight", "Right", "0, 0, 0, 0")
	add("FrameBottom", "Bottom", bottom)
	return out
}

// convertINI makes DEFAULT_INI's text one of format 3.
func convertINI(text string) (string, error) {
	var out []string
	section, frames, metrics := "", 0, 0
	for _, line := range strings.Split(strings.ReplaceAll(text, "\r\n", "\n"), "\n") {
		bare := strings.TrimSpace(strings.SplitN(line, ";", 2)[0])
		if strings.HasPrefix(bare, "[") {
			section = strings.ToLower(strings.Trim(bare, "[] "))
			switch section {
			case "sysmetrics":
				metrics++
				out = append(append(append(out, line), colors...), sizes...)
				continue
			case "window.frame":
				frames++
				// The right margin holds the caption's pattern and buttons
				out = append(out, frameSections("", "Frame", "9, 140, 4, 4", "4, 4, 0, 0")...)
				continue
			case "window.smallframe":
				frames++
				out = append(out, frameSections("Small", "SmallFrame", "3, 3, 4, 4", "3, 3, 0, 0")...)
				continue
			case "window.frame(inactive)", "window.frame(disabled)":
				line = "[Window.Caption" + section[len("window.frame"):] + "]"
			}
		}
		key := strings.ToLower(strings.TrimSpace(strings.SplitN(bare, "=", 2)[0]))
		switch {
		case section == "window.frame" || section == "window.smallframe":
			continue // replaced above
		case section == "sysmetrics" && (key == "captionfont" || key == "smallcaptionfont"):
			// Window.Frame's font, which Wine takes from here
			line = key + " = Tahoma, 8, bold"
		case key == "dpix" || key == "dpiy" || key == "dropshadows" || key == "normalindex":
			continue // gone in format 3
		case key == "filesizes":
			line = "ImageSelectType = Size"
		case section == "button.groupbox" && key == "font":
			// Bold, but measured in the window's font: its end was cut off
			continue
		}
		out = append(out, line)
	}
	if frames != 2 || metrics != 1 {
		return "", fmt.Errorf("DEFAULT_INI lacks sections of Whistler 2296's Professional")
	}
	return strings.Join(out, "\r\n"), nil
}
