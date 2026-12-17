package main

import (
	"archive/zip"
	"bytes"
	"compress/flate"
	"fmt"
	"hash/crc32"
	"os"
	"path/filepath"
	"time"
)

// PartWriter verteilt Einträge auf mehrere eigenständige ZIP-Dateien,
// jede höchstens partLimit Byte groß. Große Dateien werden vorher in
// Stücke (chunkSize) geteilt: name.teil001, name.teil002 …
const (
	partLimit = 24 * 1000 * 1000
	chunkSize = 16 * 1024 * 1024
)

type PartWriter struct {
	dir     string
	prefix  string
	idx     int
	f       *os.File
	zw      *zip.Writer
	cw      *countWriter
	Files   []string
	Entries int
	RawSum  int64
	names   map[string]bool
}

type countWriter struct {
	f *os.File
	n int64
}

func (c *countWriter) Write(p []byte) (int, error) {
	n, err := c.f.Write(p)
	c.n += int64(n)
	return n, err
}

func NewPartWriter(dir, prefix string) *PartWriter {
	return &PartWriter{dir: dir, prefix: prefix, names: map[string]bool{}}
}

func (p *PartWriter) open() error {
	p.idx++
	name := filepath.Join(p.dir, fmt.Sprintf("%s_Teil%02d.zip", p.prefix, p.idx))
	f, err := os.Create(name)
	if err != nil {
		return err
	}
	p.f = f
	p.cw = &countWriter{f: f}
	p.zw = zip.NewWriter(p.cw)
	p.Files = append(p.Files, name)
	return nil
}

func (p *PartWriter) closeCur() error {
	if p.zw == nil {
		return nil
	}
	err := p.zw.Close()
	if e := p.f.Close(); err == nil {
		err = e
	}
	p.zw, p.f, p.cw = nil, nil, nil
	return err
}

func (p *PartWriter) Close() error { return p.closeCur() }

func (p *PartWriter) uniq(name string) string {
	if !p.names[name] {
		p.names[name] = true
		return name
	}
	for i := 2; ; i++ {
		n := fmt.Sprintf("%s.doppelt%d", name, i)
		if !p.names[n] {
			p.names[n] = true
			return n
		}
	}
}

// Add legt Daten unter name ab; bei mehr als chunkSize in Stücken.
func (p *PartWriter) Add(name string, data []byte, mod time.Time) error {
	if len(data) <= chunkSize {
		return p.addOne(p.uniq(name), data, mod)
	}
	n := 0
	for off := 0; off < len(data); off += chunkSize {
		end := off + chunkSize
		if end > len(data) {
			end = len(data)
		}
		n++
		if err := p.addOne(p.uniq(fmt.Sprintf("%s.teil%03d", name, n)), data[off:end], mod); err != nil {
			return err
		}
	}
	return nil
}

// AddFile liest eine Datei stückweise (auch sehr große Dateien).
func (p *PartWriter) AddFile(name, path string) (int64, error) {
	f, err := os.Open(path)
	if err != nil {
		return 0, err
	}
	defer f.Close()
	st, err := f.Stat()
	if err != nil {
		return 0, err
	}
	size := st.Size()
	if size <= chunkSize {
		buf := make([]byte, size)
		if _, err := readFull(f, buf); err != nil {
			return 0, err
		}
		return size, p.addOne(p.uniq(name), buf, st.ModTime())
	}
	buf := make([]byte, chunkSize)
	n := 0
	var total int64
	for total < size {
		k, err := readFull(f, buf)
		if k == 0 {
			if err != nil {
				return total, err
			}
			break
		}
		n++
		if err := p.addOne(p.uniq(fmt.Sprintf("%s.teil%03d", name, n)), buf[:k], st.ModTime()); err != nil {
			return total, err
		}
		total += int64(k)
	}
	return total, nil
}

func readFull(f *os.File, buf []byte) (int, error) {
	got := 0
	for got < len(buf) {
		k, err := f.Read(buf[got:])
		got += k
		if err != nil {
			return got, err
		}
		if k == 0 {
			break
		}
	}
	return got, nil
}

func (p *PartWriter) addOne(name string, data []byte, mod time.Time) error {
	var comp bytes.Buffer
	fw, _ := flate.NewWriter(&comp, 6)
	fw.Write(data)
	fw.Close()
	method := zip.Deflate
	payload := comp.Bytes()
	if len(payload) >= len(data) {
		method = zip.Store
		payload = data
	}
	need := int64(len(payload)) + int64(len(name))*2 + 200
	if p.zw == nil || (p.cw.n+need > partLimit && p.Entries > 0 && p.cw.n > 0) {
		if err := p.closeCur(); err != nil {
			return err
		}
		if err := p.open(); err != nil {
			return err
		}
	}
	if mod.IsZero() || mod.Year() < 1981 {
		mod = time.Now()
	}
	h := &zip.FileHeader{
		Name:               name,
		Method:             method,
		CRC32:              crc32.ChecksumIEEE(data),
		CompressedSize64:   uint64(len(payload)),
		UncompressedSize64: uint64(len(data)),
		Modified:           mod,
	}
	h.SetMode(0644)
	h.SetModTime(mod) // CreateRaw setzt die DOS-Zeit sonst nicht
	w, err := p.zw.CreateRaw(h)
	if err != nil {
		return err
	}
	if _, err := w.Write(payload); err != nil {
		return err
	}
	p.Entries++
	p.RawSum += int64(len(data))
	return nil
}
