package whistler

import (
	"encoding/binary"
	"fmt"
	"math"
)

// The Start menu's two columns. Whistler 2296's explorer draws them itself, so
// its visual style says nothing of them, and XP's explorer then makes them
// plain. These sections and images are ours, drawn after the small preview of
// the "Simple Start menu" in 2296's Taskbar and Start Menu Properties: a white
// sheet on a blue frame, which is lighter on the left and at the bottom.
// XP puts the user's name at the top; in Whistler it runs up the left side.

type rgb [3]float64

var (
	panelBlue   = rgb{48, 112, 216}  // the top and the right column
	panelLight  = rgb{80, 150, 248}  // the left edge and the bottom
	panelShade  = rgb{26, 88, 190}   // the sheet's outline
	panelLine   = rgb{96, 158, 242}  // the right column's separators
	panelDisc   = rgb{52, 118, 224}  // the buttons at the bottom
	panelBright = rgb{120, 180, 255} // the same, pointed at
	panelHot    = rgb{49, 106, 197}  // MenuHilight, behind what is pointed at
	white       = rgb{255, 255, 255}
	black       = rgb{0, 0, 0}
)

const (
	panelLeft, panelRight = 214, 190 // the columns' widths
	sheetX0, sheetX1      = 24, 208  // the sheet in the left column
	sheetRadius           = 8
	panelTop              = 40  // the height of the user's name
	panelMiddle           = 306 // the list of programs
	panelMore             = 40  // All Programs
	panelBottom           = 40  // Log Off and Turn Off
	sheetEnd              = panelMore - 6
)

// paint is the 24-bit WIDTHxHEIGHT bitmap of a picture, smoothed.
func paint(width, height int, color func(x, y float64) rgb) []byte {
	const steps = 4
	stride := align(width*3, 4)
	out := make([]byte, 40+stride*height)
	le := binary.LittleEndian
	le.PutUint32(out, 40)
	le.PutUint32(out[4:], uint32(width))
	le.PutUint32(out[8:], uint32(height))
	le.PutUint16(out[12:], 1)
	le.PutUint16(out[14:], 24)
	le.PutUint32(out[20:], uint32(stride*height))
	for y := 0; y < height; y++ {
		row := out[40+(height-1-y)*stride:]
		for x := 0; x < width; x++ {
			var sum rgb
			for i := 0; i < steps*steps; i++ {
				c := color(float64(x)+(float64(i%steps)+.5)/steps, float64(y)+(float64(i/steps)+.5)/steps)
				for n := range sum {
					sum[n] += c[n]
				}
			}
			for n := range sum { // blue comes first
				row[x*3+2-n] = byte(math.Round(sum[n] / (steps * steps)))
			}
		}
	}
	return out
}

// inside tells whether a point is in a rectangle with rounded corners.
func inside(x, y, x0, y0, x1, y1, radius float64) bool {
	if x < x0 || x >= x1 || y < y0 || y >= y1 {
		return false
	}
	dx := math.Max(math.Max(x0+radius-x, x-(x1-radius)), 0)
	dy := math.Max(math.Max(y0+radius-y, y-(y1-radius)), 0)
	return dx*dx+dy*dy <= radius*radius
}

// near tells whether a point is within REACH of the line (X0,Y0)-(X1,Y1).
func near(x, y, x0, y0, x1, y1, reach float64) bool {
	along := ((x-x0)*(x1-x0) + (y-y0)*(y1-y0)) / ((x1-x0)*(x1-x0) + (y1-y0)*(y1-y0))
	along = math.Min(math.Max(along, 0), 1)
	return math.Hypot(x-x0-along*(x1-x0), y-y0-along*(y1-y0)) <= reach
}

// The left edge changes from dark to light in squares, as if it dissolved.
const (
	square       = 4
	dissolveFrom = 24
)

var dissolve = []string{
	"......",
	"#.....",
	"...#..",
	"##....",
	"#..#.#",
	"###.#.",
	".#.###",
	"##.##.",
	"####.#",
	"#.####",
	"###.##",
	"######",
}

var dissolveTo = dissolveFrom + square*len(dissolve)

func leftEdge(x, y float64) rgb {
	row := int(math.Floor((y - dissolveFrom) / square))
	if row < 0 || row < len(dissolve) && dissolve[row][int(x/square)%len(dissolve[row])] == '.' {
		return panelBlue
	}
	return panelLight
}

// sheet is the white sheet with its outline, between Y0 and Y1, on BACK.
func sheet(x, y, y0, y1 float64, back rgb) rgb {
	switch {
	case inside(x, y, sheetX0, y0, sheetX1, y1, sheetRadius):
		return white
	case inside(x, y, sheetX0-1, y0-1, sheetX1+1, y1+1, sheetRadius+1):
		return panelShade
	}
	return back
}

func programs(x, y float64) rgb {
	back := panelBlue
	if x < sheetX0+sheetRadius {
		back = leftEdge(x, y)
	}
	return sheet(x, y, 1, 1000, back)
}

func morePrograms(x, y float64) rgb {
	back := panelLight
	if x >= sheetX1-sheetRadius && y < sheetEnd {
		back = panelBlue
	}
	return sheet(x, y, -1000, sheetEnd, back)
}

// places is the right column's end; what is above it is dark blue.
func places(x, y float64) rgb {
	if inside(x, y, -100, -100, panelRight, 14, sheetRadius) {
		return panelBlue
	}
	return panelLight
}

// glyphs are the signs of the bottom's buttons: undock, log off and turn off.
var glyphs = []func(x, y float64) bool{
	func(x, y float64) bool {
		return y >= 6.5 && y < 13 && math.Abs(x-12) <= (y-6.5)*.8 || y >= 14.5 && y < 16.5 && math.Abs(x-12) < 5.2
	},
	func(x, y float64) bool {
		ring := math.Hypot(x-14, y-9.5)
		return ring <= 4 && ring >= 2.2 || near(x, y, 11.2, 12.3, 7.5, 16.5, 1) || near(x, y, 8.6, 15.2, 10.2, 16.7, .8)
	},
	func(x, y float64) bool {
		ring := math.Hypot(x-12, y-12.5)
		return ring <= 5.6 && ring >= 3.9 && !(y < 12 && math.Abs(x-12) < 2.2) || near(x, y, 12, 6.8, 12, 11.5, .9)
	},
}

func buttons(disc, back rgb) func(x, y float64) rgb {
	return func(x, y float64) rgb {
		n := int(x) / 24
		x -= float64(n * 24)
		switch out := math.Hypot(x-12, y-12); {
		case glyphs[n](x, y):
			return white
		case out <= 10.5:
			return disc
		case out <= 11.5:
			return panelLine
		}
		return back
	}
}

func arrow(color, back rgb) func(x, y float64) rgb {
	return func(x, y float64) rgb {
		if x >= 4 && math.Abs(y-12) <= 4.5-(x-4)*.9 {
			return color
		}
		return back
	}
}

// line is a separator, which fades out at both ends of its WIDTH.
func line(width float64, color, back rgb) func(x, y float64) rgb {
	return func(x, y float64) rgb {
		if y >= 1 {
			return back
		}
		strength := math.Min(math.Min(x, width-x)/16, 1)
		var c rgb
		for n := range c {
			c[n] = back[n] + strength*(color[n]-back[n])
		}
		return c
	}
}

// startPanel adds the images and gives the sections for the style's text.
func (s *style) startPanel(lang uint32) []string {
	flat := func(c rgb) func(x, y float64) rgb { return func(x, y float64) rgb { return c } }
	for _, picture := range []struct {
		name          string
		width, height int
		color         func(x, y float64) rgb
	}{
		{"USER", 8, 8, flat(panelBlue)},
		{"PROGRAMS", panelLeft, dissolveTo + 4, programs},
		{"MORE", panelLeft, panelMore, morePrograms},
		{"PLACES", panelRight, 20, places},
		{"LOGOFF", 8, 8, flat(panelLight)},
		{"BUTTONS", 72, 24, buttons(panelDisc, panelLight)},
		{"BUTTONSHOT", 72, 24, buttons(panelBright, panelHot)},
		{"ARROW", 16, 24, arrow(black, white)},
		{"ARROWHOT", 16, 24, arrow(white, panelHot)},
		{"PROGRAMSLINE", 160, 2, line(160, panelLine, white)},
		{"PLACESLINE", 140, 2, line(140, panelLine, panelBlue)},
	} {
		s.added = append(s.added, resource{id{ID: rtBitmap}, id{Name: "STARTPANEL" + picture.name + "_BMP"}, lang,
			paint(picture.width, picture.height, picture.color)})
	}
	var out []string
	section := func(name, image, sizing string, more ...string) {
		out = append(out, "", "[StartPanel."+name+"]", "BgType = ImageFile", "ImageFile = StartPanel"+image+".bmp",
			"ImageCount = 1", "SizingType = "+sizing)
		out = append(out, more...)
	}
	size := func(width, height int) string { return fmt.Sprintf("DefaultPaneSize = 0, 0, %d, %d", width, height) }
	out = append(out, "", "[StartPanel]", "BgType = None",
		size(panelLeft+panelRight, panelTop+panelMiddle+panelMore+panelBottom))
	section("UserPane", "User", "Stretch", size(panelLeft+panelRight, panelTop), "UserPicture = False",
		"TextColor = 255 255 255", "Font = Tahoma, 12, bold, italic", "FillColorHint = 48 112 216")
	section("ProgList", "Programs", "Stretch", size(panelLeft, panelMiddle),
		fmt.Sprintf("SizingMargins = %d, %d, %d, 0", sheetX0+sheetRadius, panelLeft-sheetX1+sheetRadius, dissolveTo),
		fmt.Sprintf("ContentMargins = %d, %d, 8, 4", sheetX0+4, panelLeft-sheetX1+4),
		"TextColor = 0 0 0", "HotTracking = 49 106 197", "CaptionText = 128 128 128", "FillColorHint = 255 255 255")
	section("ProgListSeparator", "ProgramsLine", "TrueSize")
	section("MorePrograms", "More", "Stretch", size(panelLeft, panelMore),
		fmt.Sprintf("SizingMargins = %d, %d, 0, %d", sheetX0+sheetRadius, panelLeft-sheetX1+sheetRadius, panelMore-1),
		fmt.Sprintf("ContentMargins = %d, %d, 2, %d", sheetX0+4, panelLeft-sheetX1+6, panelMore-sheetEnd+4),
		"TextColor = 0 0 0", "HotTracking = 49 106 197", "Font = Tahoma, 8, bold")
	section("MoreProgramsArrow", "Arrow", "TrueSize")
	section("MoreProgramsArrow(hot)", "ArrowHot", "TrueSize")
	section("PlacesList", "Places", "Stretch", size(panelRight, panelMiddle+panelMore),
		"SizingMargins = 1, 12, 1, 18", "ContentMargins = 6, 8, 8, 8",
		"TextColor = 255 255 255", "HotTracking = 160 205 255", "FillColorHint = 48 112 216")
	section("PlacesListSeparator", "PlacesLine", "TrueSize")
	section("Logoff", "Logoff", "Stretch", size(panelLeft+panelRight, panelBottom), "ContentMargins = 0, 0, 4, 2",
		"TextColor = 255 255 255", "HotTracking = 255 255 255", "FillColorHint = 80 150 248")
	section("LogoffButtons", "Buttons", "TrueSize")
	section("LogoffButtons(hot)", "ButtonsHot", "TrueSize")
	return append(out, "")
}
