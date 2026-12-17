//go:build windows

package main

import (
	"os"
	"path/filepath"
	"syscall"
	"unsafe"
)

func desktopDir() string {
	guid := [16]byte{0x3a, 0xcc, 0xbf, 0xb4, 0x2c, 0xdb, 0x4c, 0x42, 0xb0, 0x29, 0x7f, 0xe9, 0x9a, 0x87, 0xc6, 0x41}
	var p *uint16
	proc := syscall.NewLazyDLL("shell32.dll").NewProc("SHGetKnownFolderPath")
	if proc.Find() == nil {
		r, _, _ := proc.Call(uintptr(unsafe.Pointer(&guid[0])), 0, 0, uintptr(unsafe.Pointer(&p)))
		if r == 0 && p != nil {
			s := syscall.UTF16ToString((*[32768]uint16)(unsafe.Pointer(p))[:])
			syscall.NewLazyDLL("ole32.dll").NewProc("CoTaskMemFree").Call(uintptr(unsafe.Pointer(p)))
			if s != "" {
				return s
			}
		}
	}
	return filepath.Join(os.Getenv("USERPROFILE"), "Desktop")
}
