package peeditor

import (
	"bytes"
	"debug/pe"
	"encoding/binary"
	"fmt"
	"io"
	"strings"
)

// ImportsDLL reports whether the 64-bit executable at path imports dllName,
// reading only its headers and import table. debug/pe's ImportedSymbols stops
// at descriptors without an import lookup table, which PeEditor writes.
func ImportsDLL(path, dllName string) (bool, error) {
	f, err := pe.Open(path)
	if err != nil {
		return false, err
	}
	defer f.Close()
	opt, ok := f.OptionalHeader.(*pe.OptionalHeader64)
	if !ok {
		return false, fmt.Errorf("not a 64-bit executable")
	}
	at := func(rva uint32, buf []byte) error {
		for _, s := range f.Sections {
			if rva >= s.VirtualAddress && rva-s.VirtualAddress < s.Size {
				n, err := s.ReadAt(buf, int64(rva-s.VirtualAddress))
				if n == 0 {
					return err
				}
				return nil
			}
		}
		return io.ErrUnexpectedEOF
	}
	rva := opt.DataDirectory[pe.IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress
	if rva == 0 {
		return false, nil
	}
	for range 4096 {
		desc := make([]byte, 20)
		if err := at(rva, desc); err != nil {
			return false, err
		}
		if isZeroBytes(desc) {
			return false, nil
		}
		name := make([]byte, len(dllName)+1)
		if at(binary.LittleEndian.Uint32(desc[12:16]), name) == nil {
			if end := bytes.IndexByte(name, 0); end >= 0 && strings.EqualFold(string(name[:end]), dllName) {
				return true, nil
			}
		}
		rva += 20
	}
	return false, fmt.Errorf("import table without an end")
}
