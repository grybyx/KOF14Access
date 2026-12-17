//go:build windows

package main

// Controller ausserhalb des Spielprozesses lesen: Steam Input versteckt den echten Controller
// im Spielprozess vor XInput und SDL. Der Server laeuft mit bereinigter Umgebung und benutzt
// eine private Kopie der XInput-DLL. Meldung bei Aenderung und mindestens jede Sekunde:
//   P <Knoepfe hex> <lx> <ly> <Plaetze als Bitmaske>

import (
	"fmt"
	"os"
	"path/filepath"
	"syscall"
	"time"
	"unsafe"
)

type xinputState struct {
	packet  uint32
	buttons uint16
	lt, rt  uint8
	lx, ly  int16
	rx, ry  int16
}

func padLoop() {
	sys := os.Getenv("SystemRoot")
	if sys == "" {
		sys = `C:\Windows`
	}
	// 32-Bit-Server: System32 wird von Windows auf SysWOW64 umgeleitet
	src := filepath.Join(sys, "System32", "xinput1_4.dll")
	dst := filepath.Join(os.TempDir(), "KOFXIVAccess_xinput1_4.dll")
	path := src
	if b, err := os.ReadFile(src); err == nil {
		if os.WriteFile(dst, b, 0644) == nil {
			path = dst
		}
	}
	dll, err := syscall.LoadDLL(path)
	if err != nil {
		logf("XInput nicht ladbar (%s): %v", path, err)
		return
	}
	proc, err := dll.FindProc("XInputGetState")
	if err != nil {
		logf("XInputGetState fehlt: %v", err)
		return
	}
	logf("Controller-Abfrage ueber %s", path)
	var last string
	lastSend := time.Now()
	for {
		var btn uint16
		var lx, ly int16
		slots := 0
		for i := 0; i < 4; i++ {
			var st xinputState
			r, _, _ := proc.Call(uintptr(i), uintptr(unsafe.Pointer(&st)))
			if r == 0 {
				if slots == 0 || (lx == 0 && ly == 0) {
					lx, ly = st.lx, st.ly
				}
				slots |= 1 << i
				btn |= st.buttons
			}
		}
		// Achsen grob runden, damit Rauschen keine Flut erzeugt
		qx, qy := int(lx)/2048*2048, int(ly)/2048*2048
		msg := fmt.Sprintf("P %04x %d %d %d", btn, qx, qy, slots)
		if msg != last || time.Since(lastSend) > time.Second {
			send(msg)
			last = msg
			lastSend = time.Now()
		}
		time.Sleep(10 * time.Millisecond)
	}
}
