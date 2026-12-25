package whistler

// Resources of a PE file: read with their names, and written as a file that
// holds nothing else (a visual style is a DLL without code).

import (
	"encoding/binary"
	"fmt"
	"sort"
	"unicode/utf16"

	"win4wine/w4w/internal/pe"
)

// id is a resource's type or name: a string, or a number when Name is "".
type id struct {
	Name string
	ID   uint32
}

type resource struct {
	Type, Name id
	Lang       uint32
	Data       []byte
}

const rtBitmap = 2

func utf16le(s string) []byte {
	var out []byte
	for _, u := range utf16.Encode([]rune(s)) {
		out = binary.LittleEndian.AppendUint16(out, u)
	}
	return out
}

func fromUTF16(data []byte) string {
	units := make([]uint16, len(data)/2)
	for i := range units {
		units[i] = binary.LittleEndian.Uint16(data[2*i:])
	}
	return string(utf16.Decode(units))
}

// readResources are the resources of the PE file DATA. A damaged file, whose
// offsets point outside of it, gives an error.
func readResources(data []byte) (out []resource, err error) {
	defer func() {
		if r := recover(); r != nil {
			out, err = nil, fmt.Errorf("not a readable visual style (%v)", r)
		}
	}()
	if len(data) < 64 || string(data[:2]) != "MZ" {
		return nil, fmt.Errorf("not a visual style: no PE file")
	}
	data = data[:len(data):len(data)] // reads past the end panic, spare capacity or not
	f := pe.Parse(data)
	if !f.HasSignature() || f.ResRVA == 0 {
		return nil, fmt.Errorf("not a visual style: a PE file without resources")
	}
	root, ok := f.Offset(f.ResRVA)
	if !ok {
		return nil, fmt.Errorf("not a visual style: its resources are missing")
	}
	named := func(e pe.Entry) id {
		if e.Name&0x80000000 == 0 {
			return id{ID: e.Name}
		}
		at := root + int(e.Name&0x7fffffff)
		return id{Name: fromUTF16(data[at+2 : at+2+2*int(pe.U16(data, at))])}
	}
	folder := func(e pe.Entry) []pe.Entry {
		if e.Target&0x80000000 == 0 {
			panic("a resource where a folder belongs")
		}
		return f.Entries(root + int(e.Target&0x7fffffff))
	}
	for _, t := range f.Entries(root) {
		for _, n := range folder(t) {
			for _, l := range folder(n) {
				at := root + int(l.Target)
				start, ok := f.Offset(pe.U32(data, at))
				if !ok {
					panic("a resource outside the file")
				}
				size := int(pe.U32(data, at+4))
				if size < 0 || size > len(data)-start {
					panic("a resource that ends outside the file")
				}
				out = append(out, resource{named(t), named(n), l.Name, data[start : start+size]})
			}
		}
	}
	return out, nil
}

// before orders IDs as a resource directory must be: names first, by their
// letters, then numbers.
func (a id) before(b id) bool {
	if (a.Name != "") != (b.Name != "") {
		return a.Name != ""
	}
	if a.Name != b.Name {
		return a.Name < b.Name
	}
	return a.ID < b.ID
}

func align(n, to int) int { return (n + to - 1) / to * to }

// writeResources is a 32-bit DLL with the resources LIST and no code.
func writeResources(list []resource) []byte {
	const rva, headers, fileAlign, pageAlign = 0x1000, 0x200, 0x200, 0x1000
	list = append([]resource(nil), list...)
	sort.SliceStable(list, func(i, j int) bool {
		a, b := list[i], list[j]
		if a.Type != b.Type {
			return a.Type.before(b.Type)
		}
		if a.Name != b.Name {
			return a.Name.before(b.Name)
		}
		return a.Lang < b.Lang
	})

	// The tree: types, their names, their languages.
	type node struct {
		id       id
		children []*node
		leaf     int
	}
	root := &node{}
	child := func(parent *node, key id) *node {
		if n := len(parent.children); n > 0 && parent.children[n-1].id == key {
			return parent.children[n-1]
		}
		c := &node{id: key, leaf: -1}
		parent.children = append(parent.children, c)
		return c
	}
	for i, r := range list {
		child(child(child(root, r.Type), r.Name), id{ID: r.Lang}).leaf = i
	}

	// Where everything goes: folders, data entries, names, data.
	var folders []*node
	level := []*node{root}
	for depth := 0; depth < 3; depth++ {
		var next []*node
		for _, n := range level {
			folders = append(folders, n)
			next = append(next, n.children...)
		}
		level = next
	}
	at := map[*node]int{}
	pos := 0
	for _, n := range folders {
		at[n] = pos
		pos += 16 + 8*len(n.children)
	}
	entries := pos
	pos += 16 * len(list)
	texts := map[string]int{}
	for _, n := range folders {
		for _, c := range n.children {
			if _, ok := texts[c.id.Name]; c.id.Name != "" && !ok {
				texts[c.id.Name] = pos
				pos += 2 + len(utf16le(c.id.Name))
			}
		}
	}
	offsets := make([]int, len(list))
	for i, r := range list {
		pos = align(pos, 8)
		offsets[i] = pos
		pos += len(r.Data)
	}

	le := binary.LittleEndian
	section := make([]byte, align(pos, fileAlign))
	for _, n := range folders {
		p := at[n]
		names := 0
		for i, c := range n.children {
			key, target := c.id.ID, 0
			if c.id.Name != "" {
				names++
				key = uint32(texts[c.id.Name]) | 0x80000000
			}
			if c.leaf >= 0 {
				target = entries + 16*c.leaf
				le.PutUint32(section[p+20+8*i:], uint32(target))
			} else {
				le.PutUint32(section[p+20+8*i:], uint32(at[c])|0x80000000)
			}
			le.PutUint32(section[p+16+8*i:], key)
		}
		le.PutUint16(section[p+12:], uint16(names))
		le.PutUint16(section[p+14:], uint16(len(n.children)-names))
	}
	for name, p := range texts {
		text := utf16le(name)
		le.PutUint16(section[p:], uint16(len(text)/2))
		copy(section[p+2:], text)
	}
	for i, r := range list {
		le.PutUint32(section[entries+16*i:], uint32(rva+offsets[i]))
		le.PutUint32(section[entries+16*i+4:], uint32(len(r.Data)))
		copy(section[offsets[i]:], r.Data)
	}

	head := make([]byte, headers)
	copy(head, "MZ")
	le.PutUint32(head[0x3c:], 0x40)
	copy(head[0x40:], "PE\x00\x00")
	le.PutUint16(head[0x44:], 0x14c) // i386
	le.PutUint16(head[0x46:], 1)     // sections
	le.PutUint16(head[0x54:], 224)   // the optional header's size
	le.PutUint16(head[0x56:], 0x2102)
	opt := head[0x58:]
	le.PutUint16(opt, 0x10b)
	le.PutUint32(opt[8:], uint32(len(section)))
	le.PutUint32(opt[20:], rva)
	le.PutUint32(opt[24:], rva)
	le.PutUint32(opt[28:], 0x10000000) // image base
	le.PutUint32(opt[32:], pageAlign)
	le.PutUint32(opt[36:], fileAlign)
	le.PutUint16(opt[40:], 4) // system version 4.0, as the subsystem's
	le.PutUint16(opt[48:], 4)
	le.PutUint32(opt[56:], uint32(rva+align(len(section), pageAlign)))
	le.PutUint32(opt[60:], headers)
	le.PutUint16(opt[68:], 2) // GUI
	le.PutUint32(opt[72:], 0x100000)
	le.PutUint32(opt[76:], 0x1000)
	le.PutUint32(opt[80:], 0x100000)
	le.PutUint32(opt[84:], 0x1000)
	le.PutUint32(opt[92:], 16)
	le.PutUint32(opt[96+16:], rva)
	le.PutUint32(opt[96+20:], uint32(pos))
	table := opt[224:]
	copy(table, ".rsrc")
	le.PutUint32(table[8:], uint32(pos))
	le.PutUint32(table[12:], rva)
	le.PutUint32(table[16:], uint32(len(section)))
	le.PutUint32(table[20:], headers)
	le.PutUint32(table[36:], 0x40000040) // initialized data, readable
	return append(head, section...)
}
