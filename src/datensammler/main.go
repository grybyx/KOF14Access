package main

// KOFXIVAccess_Daten_sammeln: packt Protokolle, Einstellungen und Absturzberichte des Mods
// in ZIP-Dateien (je hoechstens etwa 24 MB) auf den Desktop. Liegt im Spielordner.

import (
	"bufio"
	"fmt"
	"os"
	"path/filepath"
	"sort"
	"strings"
	"time"
)

const version = "1.0.0"

func main() {
	start := time.Now()
	exe, _ := os.Executable()
	game := filepath.Dir(exe)
	if len(os.Args) > 1 && !strings.HasPrefix(os.Args[1], "-") {
		game = os.Args[1]
	}
	fmt.Printf("KOFXIVAccess – Daten sammeln, Version %s\n", version)
	desk := desktopDir()
	if st, err := os.Stat(desk); err != nil || !st.IsDir() {
		desk = game
	}
	pw := NewPartWriter(desk, "KOFXIVAccess_Daten_"+start.Format("2006-01-02_1504"))
	var rep []string
	note := func(f string, a ...any) { rep = append(rep, fmt.Sprintf(f, a...)) }
	note("KOFXIVAccess_Daten_sammeln %s, %s", version, start.Format("2006-01-02 15:04:05"))
	note("Spielordner: %s", game)

	addDir := func(zipDir, dir string, maxAge time.Duration) {
		filepath.Walk(dir, func(p string, info os.FileInfo, err error) error {
			if err != nil || info.IsDir() {
				return nil
			}
			low := strings.ToLower(info.Name())
			if strings.HasSuffix(low, ".exe") || strings.HasSuffix(low, ".dll") {
				return nil
			}
			if maxAge > 0 && time.Since(info.ModTime()) > maxAge {
				return nil
			}
			rel, _ := filepath.Rel(dir, p)
			if _, err := pw.AddFile(zipDir+"/"+filepath.ToSlash(rel), p); err == nil {
				note("gepackt: %s (%d Byte)", p, info.Size())
			}
			return nil
		})
	}
	addDir("mod", filepath.Join(game, "KOFXIVAccess"), 7*24*time.Hour)
	if la := os.Getenv("LOCALAPPDATA"); la != "" {
		addDir("mod_localappdata", filepath.Join(la, "KOFXIVAccess"), 7*24*time.Hour)
		// Absturzberichte
		if ents, err := os.ReadDir(filepath.Join(la, "CrashDumps")); err == nil {
			for _, e := range ents {
				if strings.Contains(strings.ToLower(e.Name()), "kofxiv") {
					p := filepath.Join(la, "CrashDumps", e.Name())
					if st, err := os.Stat(p); err == nil && st.Size() < 60<<20 && time.Since(st.ModTime()) < 14*24*time.Hour {
						pw.AddFile("absturz/"+e.Name(), p)
						note("gepackt: %s", p)
					}
				}
			}
		}
		for _, wer := range []string{`Microsoft\Windows\WER\ReportArchive`, `Microsoft\Windows\WER\ReportQueue`} {
			base := filepath.Join(la, wer)
			ents, _ := os.ReadDir(base)
			for _, e := range ents {
				if e.IsDir() && strings.Contains(strings.ToLower(e.Name()), "kofxiv") {
					addDir("absturz/wer/"+e.Name(), filepath.Join(base, e.Name()), 14*24*time.Hour)
				}
			}
		}
	}
	// Dateiliste des Spielordners (oberste Ebene und Mod-Ordner)
	var list []string
	ents, _ := os.ReadDir(game)
	for _, e := range ents {
		if info, err := e.Info(); err == nil {
			list = append(list, fmt.Sprintf("%s\t%d\t%s", e.Name(), info.Size(), info.ModTime().Format("2006-01-02 15:04")))
		}
	}
	filepath.Walk(filepath.Join(game, "KOFXIVAccess"), func(p string, info os.FileInfo, err error) error {
		if err == nil && !info.IsDir() {
			rel, _ := filepath.Rel(game, p)
			list = append(list, fmt.Sprintf("%s\t%d\t%s", rel, info.Size(), info.ModTime().Format("2006-01-02 15:04")))
		}
		return nil
	})
	sort.Strings(list)
	pw.Add("dateiliste.txt", []byte(strings.Join(list, "\r\n")+"\r\n"), time.Time{})
	pw.Add("bericht.txt", []byte("\xef\xbb\xbf"+strings.Join(rep, "\r\n")+"\r\n"), time.Time{})
	pw.Close()
	fmt.Printf("Fertig. %d ZIP-Datei(en) auf dem Desktop:\n", len(pw.Files))
	for _, f := range pw.Files {
		fmt.Println("  " + filepath.Base(f))
	}
	fmt.Println("Bitte im Chat anhängen, dazu ein Satz, was auffällig war (mit Uhrzeit).")
	fmt.Println()
	fmt.Println("Zum Beenden die Eingabetaste drücken.")
	bufio.NewReader(os.Stdin).ReadString('\n')
}
