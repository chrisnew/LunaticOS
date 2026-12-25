package whistler

import (
	"bytes"
	"encoding/binary"
	"strings"
	"testing"
)

// bitmap is an 8-bit WIDTHxHEIGHT DIB whose pixel (x,y) is VALUE(x,y).
func bitmap(width, height int, value func(x, y int) byte) []byte {
	head := make([]byte, 40+4*2)
	le := binary.LittleEndian
	le.PutUint32(head, 40)
	le.PutUint32(head[4:], uint32(width))
	le.PutUint32(head[8:], uint32(height))
	le.PutUint16(head[12:], 1)
	le.PutUint16(head[14:], 8)
	le.PutUint32(head[32:], 2)
	for y := height - 1; y >= 0; y-- {
		row := make([]byte, align(width, 4))
		for x := 0; x < width; x++ {
			row[x] = value(x, y)
		}
		head = append(head, row...)
	}
	return head
}

const sampleINI = "[SysMetrics]\r\nBtnface = 1 2 3\r\nCaptionFont = tahoma, 8\r\nDpiX = 96  \r\n\r\n" +
	"[button.radiobutton]\r\nFileSizes = 16, 18 ; sizes\r\nNormalIndex = 1\r\nImageFile1 = a.bmp\r\n" +
	"[button.groupbox]\r\nfont = tahoma, 8, bold\r\nTextColor = 1 1 1\r\n" +
	"[Window.Frame]\r\nImageFile = frameZBlue.bmp\r\nTextColor = 9 9 9\r\n\r\n;note\r\n[Window.Frame(Inactive)]\r\nTextColor = 4 5 6\r\n" +
	"[Window.SmallFrame]\r\nImageFile = ToolFrameBlue.bmp\r\n[Window.CloseButton]\r\nImageFile = closeBlue.bmp\r\n"

func stringBlock(texts map[int]string) []byte {
	var data []byte
	for i := 0; i < 16; i++ {
		data = append(binary.LittleEndian.AppendUint16(data, uint16(len(texts[i]))), utf16le(texts[i])...)
	}
	return data
}

// sample is a made-up visual style of format 2: no Microsoft data.
func sample(version byte) []byte {
	picture := func(name string, w, h int) resource {
		return resource{id{ID: rtBitmap}, id{Name: name}, 0x409, bitmap(w, h, func(x, y int) byte { return byte(x ^ y<<3) })}
	}
	return writeResources([]resource{
		{id{Name: "TEXTFILE"}, id{Name: "DEFAULT_INI"}, 0x409, utf16le(sampleINI)},
		{id{Name: "PACKTHEM_VERSION"}, id{ID: 1}, 0x409, []byte{version, 0}},
		{id{Name: "COLORNAMES"}, id{ID: 1}, 0x409, utf16le("Default\x00\x00")},
		{id{ID: rtString}, id{ID: 313}, 0x409, stringBlock(map[int]string{8: "tahoma, 8", 9: "a font"})},      // 5000
		{id{ID: rtString}, id{ID: 376}, 0x409, stringBlock(map[int]string{0: "Made-up", 1: "Made-up style"})}, // 6000
		picture("FRAMEZBLUE_BMP", 450, 52), picture("TOOLFRAMEBLUE_BMP", 96, 41),
		picture("CLOSEBLUE_BMP", 204, 21), picture("MAXIMIZEBLUE_BMP", 204, 21), picture("MINIMIZEBLUE_BMP", 204, 21),
		picture("RESTOREBLUE_BMP", 204, 21), picture("HELPBLUE_BMP", 204, 21),
	})
}

func TestConvert(t *testing.T) {
	data, err := Convert(sample(2))
	if err != nil {
		t.Fatal(err)
	}
	list, err := readResources(data)
	if err != nil {
		t.Fatal(err)
	}
	s := &style{list: list}
	if v := s.find("PACKTHEM_VERSION", id{ID: 1}); v == nil || !bytes.Equal(v.Data, []byte{3, 0}) {
		t.Errorf("version: %v", v)
	}
	if v := s.find("COLORNAMES", id{ID: 1}); v == nil || fromUTF16(v.Data) != "Default\x00\x00" {
		t.Errorf("color names: %v", v)
	}
	// The name moved from 6000 to 5000, in place of the fonts
	names := s.find("", id{})
	for i, r := range s.list {
		if r.Type == (id{ID: rtString}) {
			if names != nil {
				t.Errorf("a second string block: %v", r.Name)
			}
			names = &s.list[i]
		}
	}
	if names == nil || names.Name.ID != 313 ||
		!bytes.Equal(names.Data, stringBlock(map[int]string{8: "Made-up", 9: "Made-up style"})) {
		t.Errorf("strings: %v", names)
	}
	// Each state's piece comes from the same place of its image
	for _, c := range []struct {
		name         string
		w, h, x0, y0 int
	}{
		{"FRAMECAPTION_BMP", 150, 22, 0, 0}, {"FRAMELEFT_BMP", 4, 26, 0, 22}, {"FRAMERIGHT_BMP", 4, 26, 146, 22},
		{"FRAMEBOTTOM_BMP", 150, 4, 0, 48}, {"SMALLFRAMERIGHT_BMP", 3, 22, 29, 16},
	} {
		_, d, err := s.bitmap(c.name)
		if err != nil {
			t.Fatal(err)
		}
		if d.width != states*c.w || d.height != c.h {
			t.Errorf("%s: %dx%d", c.name, d.width, d.height)
			continue
		}
		frame := 150
		if strings.HasPrefix(c.name, "SMALL") {
			frame = 32
		}
		for y := 0; y < d.height; y++ {
			for x := 0; x < d.width; x++ {
				from := x/c.w*frame + c.x0 + x%c.w
				if got, want := d.pixels[(d.height-1-y)*d.stride+x], byte(from^(y+c.y0)<<3); got != want {
					t.Fatalf("%s (%d,%d): %d, want %d", c.name, x, y, got, want)
				}
			}
		}
	}
	if _, d, err := s.bitmap("CLOSEBLUE_BMP"); err != nil || d.width != 204 || d.height != 17 {
		t.Errorf("close button: %v %v", d, err)
	}
	text := fromUTF16(s.find("TEXTFILE", id{Name: "DEFAULT_INI"}).Data)
	for _, want := range []string{"Btnface = 1 2 3", "CaptionBarHeight = 21", "[Window.Caption]\r\n", "[Window.FrameBottom]\r\n",
		"[Window.SmallFrameLeft]\r\n", "[Window.Caption(inactive)]\r\nTextColor = 4 5 6", "ImageSelectType = Size\r\nImageFile1 = a.bmp",
		"captionfont = Tahoma, 8, bold", "[Window.CloseButton]\r\nImageFile = closeBlue.bmp", "[button.groupbox]\r\nTextColor = 1 1 1"} {
		if !strings.Contains(text, want) {
			t.Errorf("the ini lacks %q:\n%s", want, text)
		}
	}
	// The Start menu's sections, with an image for each that names one
	panel := text[strings.Index(text, "[StartPanel]"):]
	images := 0
	for _, line := range strings.Split(panel, "\r\n") {
		if file, ok := strings.CutPrefix(line, "ImageFile = "); ok {
			images++
			name := strings.ToUpper(strings.ReplaceAll(file, ".", "_"))
			if _, d, err := s.bitmap(name); err != nil || d.bytes != 3 {
				t.Errorf("%s: %v %v", name, d, err)
			}
		}
	}
	if images != 11 {
		t.Errorf("the Start menu has %d images", images)
	}
	if _, d, err := s.bitmap("STARTPANELPROGRAMS_BMP"); err != nil {
		t.Error(err)
	} else { // the last row: light edge, white sheet, blue between the columns
		for x, want := range map[int]rgb{0: panelLight, panelLeft / 2: white, panelLeft - 1: panelBlue} {
			if got := (rgb{float64(d.pixels[x*3+2]), float64(d.pixels[x*3+1]), float64(d.pixels[x*3])}); got != want {
				t.Errorf("the programs' column at %d: %v, want %v", x, got, want)
			}
		}
	}
	for _, gone := range []string{"[Window.Frame]", "[Window.SmallFrame]", "9 9 9", "DpiX", "FileSizes", "NormalIndex"} {
		if strings.Contains(text, gone) {
			t.Errorf("the ini still has %q", gone)
		}
	}
}

func TestConvertRefuses(t *testing.T) {
	whole := sample(2)
	for name, data := range map[string][]byte{
		"nothing": nil, "text": []byte("hello"), "format 3": sample(3), "format 4": sample(4),
		"cut short": whole[:len(whole)/2],
		"another style": writeResources([]resource{{id{Name: "PACKTHEM_VERSION"}, id{ID: 1}, 0, []byte{2, 0}},
			{id{Name: "TEXTFILE"}, id{Name: "DEFAULT_INI"}, 0, utf16le(sampleINI)}}),
	} {
		if out, err := Convert(data); err == nil || out != nil {
			t.Errorf("%s: converted", name)
		}
	}
}

func TestThemeFile(t *testing.T) {
	got := string(themeFile([]byte("[Theme]\r\nDisplayName=@x.dll,-1\r\n[Control Panel\\Desktop]\r\nWallpaper=%WinDir%a.bmp\r\n" +
		"Wallpaper.MUI=@x.dll,-2\r\nWallpaperStyle=2\r\n[VisualStyles]\r\nPath=%ResourceDir%\\a\r\nColorStyle=NormalColor\r\nSize=NormalSize\r\n")))
	want := "[Theme]\r\nDisplayName=Whistler Professional\r\n[Control Panel\\Desktop]\r\nWallpaper=\r\nWallpaperStyle=2\r\n" +
		"[VisualStyles]\r\nPath=%ResourceDir%\\Themes\\Professional\\Professional.msstyles\r\nColorStyle=Default\r\nSize=Default\r\n"
	if got != want {
		t.Errorf("%q", got)
	}
}
