//go:build !windows

package main

import "os"

func desktopDir() string {
	if d := os.Getenv("SAMMLER_DESKTOP"); d != "" {
		return d
	}
	return "."
}
