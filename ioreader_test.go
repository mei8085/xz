// Copyright 2014-2022 Ulrich Kunitz. All rights reserved.
// Use of this source code is governed by a BSD-style
// license that can be found in the LICENSE file.

package xz

import (
	"errors"
	"io"
	"testing"
)

// finiteReader returns its data then io.EOF.
type finiteReader struct {
	data []byte
	pos  int
}

func (f *finiteReader) Read(p []byte) (int, error) {
	if f.pos >= len(f.data) {
		return 0, io.EOF
	}
	n := copy(p, f.data[f.pos:])
	f.pos += n
	return n, nil
}

// flakyReader returns (0, nil) a few times between real bytes.
type flakyReader struct {
	data      []byte
	pos       int
	emptyLeft int
}

func (f *flakyReader) Read(p []byte) (int, error) {
	if f.emptyLeft > 0 {
		f.emptyLeft--
		return 0, nil
	}
	if f.pos >= len(f.data) {
		return 0, io.EOF
	}
	f.emptyLeft = 2
	n := copy(p, f.data[f.pos:])
	f.pos += n
	return n, nil
}

func TestProgressReaderPassesDataAndEOF(t *testing.T) {
	want := []byte{1, 2, 3, 4, 5}
	pr := newProgressReader(&finiteReader{data: want})
	got, err := io.ReadAll(pr)
	if err != nil {
		t.Fatalf("ReadAll: %v", err)
	}
	if string(got) != string(want) {
		t.Fatalf("got %v; want %v", got, want)
	}
}

func TestProgressReaderToleratesSparseReads(t *testing.T) {
	want := []byte{9, 8, 7, 6}
	pr := newProgressReader(&flakyReader{data: want})
	got, err := io.ReadAll(pr)
	if err != nil {
		t.Fatalf("sparse reads must be tolerated, got %v", err)
	}
	if string(got) != string(want) {
		t.Fatalf("got %v; want %v", got, want)
	}
}

func TestProgressReaderRejectsEndlessEmptyReads(t *testing.T) {
	pr := newProgressReader(&zeroProgressReader{data: []byte{1, 2}})
	buf := make([]byte, 4)
	if _, err := io.ReadFull(pr, buf); !errors.Is(err, io.ErrNoProgress) {
		t.Fatalf("ReadFull returned %v; want io.ErrNoProgress", err)
	}
}

func TestNewProgressReaderIsIdempotent(t *testing.T) {
	inner := &finiteReader{data: []byte{1}}
	once := newProgressReader(inner)
	twice := newProgressReader(once)
	if once != twice {
		t.Fatal("wrapping an already progress-guarded reader added another layer")
	}
}
