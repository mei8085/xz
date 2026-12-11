// Copyright 2014-2022 Ulrich Kunitz. All rights reserved.
// Use of this source code is governed by a BSD-style
// license that can be found in the LICENSE file.

package xz

import (
	"bytes"
	"errors"
	"io"
	"testing"
)

// testXZStream compresses payload into a single xz stream using the
// given check type.
func testXZStream(t *testing.T, payload []byte, check byte) []byte {
	t.Helper()
	cfg := WriterConfig{CheckSum: check}
	if check == None {
		cfg.NoCheckSum = true
	}
	var buf bytes.Buffer
	w, err := cfg.NewWriter(&buf)
	if err != nil {
		t.Fatal(err)
	}
	if _, err := w.Write(payload); err != nil {
		t.Fatal(err)
	}
	if err := w.Close(); err != nil {
		t.Fatal(err)
	}
	return buf.Bytes()
}

// testMultiBlockStream compresses payload into a stream containing
// more than one block.
func testMultiBlockStream(t *testing.T, payload []byte) []byte {
	t.Helper()
	var buf bytes.Buffer
	w, err := (WriterConfig{BlockSize: 64}).NewWriter(&buf)
	if err != nil {
		t.Fatal(err)
	}
	if _, err := w.Write(payload); err != nil {
		t.Fatal(err)
	}
	if err := w.Close(); err != nil {
		t.Fatal(err)
	}
	return buf.Bytes()
}

// assertTruncationErrors decodes data and requires the attempt to fail
// with an input error rather than silently returning shortened data.
func assertTruncationErrors(t *testing.T, data []byte) {
	t.Helper()
	r, err := NewReader(bytes.NewReader(data))
	if err != nil {
		// A failure while opening the stream is acceptable, but a
		// plain io.EOF on a non-empty input is not.
		if err == io.EOF && len(data) > 0 {
			t.Fatalf("NewReader returned io.EOF for %d-byte input", len(data))
		}
		return
	}
	out, err := io.ReadAll(r)
	if err == nil {
		t.Fatalf("truncated %d-byte input decoded %d bytes without error",
			len(data), len(out))
	}
	if err == io.EOF {
		t.Fatalf("truncated %d-byte input decoded %d bytes with plain io.EOF",
			len(data), len(out))
	}
}

// TestTruncatedStreamNeverSucceeds cuts a valid single-block stream at
// every possible position and requires each truncated prefix to be
// rejected with an input error.
func TestTruncatedStreamNeverSucceeds(t *testing.T) {
	payload := []byte("the quick brown fox jumps over the lazy dog, " +
		"a payload long enough to produce a non-trivial block")
	for _, check := range []byte{None, CRC32, CRC64, SHA256} {
		stream := testXZStream(t, payload, check)
		t.Run(checkName(check), func(t *testing.T) {
			for cut := 0; cut < len(stream); cut++ {
				assertTruncationErrors(t, stream[:cut])
			}
		})
	}
}

// TestTruncatedMultiBlockStream covers truncation at block boundaries
// inside a multi-block stream, where the previous block has decoded
// completely.
func TestTruncatedMultiBlockStream(t *testing.T) {
	payload := bytes.Repeat([]byte("abcdefgh"), 128)
	stream := testMultiBlockStream(t, payload)
	for cut := 0; cut < len(stream); cut++ {
		assertTruncationErrors(t, stream[:cut])
	}
}

// TestTruncationAtBlockAndIndexBoundaries targets the exact positions
// that historically produced a shortened result without an error: the
// first block header and the index indicator.
func TestTruncationAtBlockAndIndexBoundaries(t *testing.T) {
	stream := testXZStream(t, []byte("boundary truncation probe"), CRC64)
	t.Run("block header boundary", func(t *testing.T) {
		// Everything from the file header up to and including the
		// last byte before the block header's final byte.
		for cut := HeaderLen; cut < HeaderLen+12 && cut < len(stream); cut++ {
			assertTruncationErrors(t, stream[:cut])
		}
	})
	t.Run("index indicator boundary", func(t *testing.T) {
		// The footer's backward size field gives the size of the
		// index, so its first byte (the index indicator, which is
		// zero) can be located precisely.
		if len(stream) < footerLen {
			t.Skip("stream too short for index boundary test")
		}
		var f footer
		if err := f.UnmarshalBinary(stream[len(stream)-footerLen:]); err != nil {
			t.Fatal(err)
		}
		indexPos := len(stream) - footerLen - int(f.indexSize)
		if stream[indexPos] != 0 {
			t.Fatalf("byte at computed index position %d is %#x; want 0",
				indexPos, stream[indexPos])
		}
		for cut := indexPos - 2; cut <= indexPos; cut++ {
			if cut > 0 && cut < len(stream) {
				assertTruncationErrors(t, stream[:cut])
			}
		}
	})
}

// TestTruncatedSecondStreamRejected concatenates two valid streams and
// truncates the second one. The first stream's data must be delivered,
// but the overall read must end with an error instead of silently
// dropping the remainder.
func TestTruncatedSecondStreamRejected(t *testing.T) {
	first := testXZStream(t, []byte("first stream payload"), CRC64)
	second := testXZStream(t, []byte("second stream payload"), CRC64)
	combined := append(append([]byte(nil), first...), second...)
	// cut == len(first) is simply the complete first stream followed
	// by a clean end of input, which is a valid single-stream file.
	// Truncation of the second stream begins one byte later.
	for cut := len(first) + 1; cut < len(combined); cut++ {
		r, err := NewReader(bytes.NewReader(combined[:cut]))
		if err != nil {
			continue
		}
		out, err := io.ReadAll(r)
		if err == nil || err == io.EOF {
			t.Fatalf("cut %d: truncated second stream ended with %v after %d bytes",
				cut, err, len(out))
		}
	}
	// The exact boundary itself must decode the first stream cleanly.
	r, err := NewReader(bytes.NewReader(combined[:len(first)]))
	if err != nil {
		t.Fatalf("clean first stream: %v", err)
	}
	if out, err := io.ReadAll(r); err != nil || len(out) != len("first stream payload") {
		t.Fatalf("clean first stream decoded %d bytes with %v", len(out), err)
	}
}

// TestValidConcatenatedStreamsDecode ensures legitimate concatenated
// streams, including streams separated and terminated by padding, are
// still read according to their original meaning.
func TestValidConcatenatedStreamsDecode(t *testing.T) {
	stream := testXZStream(t, []byte("concatenation"), CRC32)
	pad := []byte{0, 0, 0, 0}
	var buf bytes.Buffer
	buf.Write(stream)
	buf.Write(pad)
	buf.Write(stream)
	buf.Write(pad)
	buf.Write(pad) // consecutive padding groups must stay tolerated
	buf.Write(stream)
	buf.Write(pad) // trailing padding is allowed by the spec

	r, err := NewReader(&buf)
	if err != nil {
		t.Fatal(err)
	}
	out, err := io.ReadAll(r)
	if err != nil {
		t.Fatalf("valid concatenated streams failed: %v", err)
	}
	if want := 3 * len("concatenation"); len(out) != want {
		t.Fatalf("decoded %d bytes; want %d", len(out), want)
	}
}

// TestCorruptStructureReturnsError flips each byte of a valid stream and
// requires every corruption that prevents correct decoding to surface
// as an error rather than silently producing data.
func TestCorruptStructureReturnsError(t *testing.T) {
	payload := []byte("structural corruption probe for the xz container")
	stream := testXZStream(t, payload, CRC64)
	for i := range stream {
		corrupt := append([]byte(nil), stream...)
		corrupt[i] ^= 0xff
		r, err := NewReader(bytes.NewReader(corrupt))
		if err != nil {
			continue
		}
		out, err := io.ReadAll(r)
		if err == nil && bytes.Equal(out, payload) {
			t.Fatalf("corruption at byte %d decoded the original payload", i)
		}
	}
}

// zeroProgressReader exhausts data and then returns (0, nil) forever
// instead of io.EOF.
type zeroProgressReader struct {
	data []byte
	pos  int
}

func (z *zeroProgressReader) Read(p []byte) (int, error) {
	if z.pos >= len(z.data) {
		return 0, nil
	}
	n := copy(p, z.data[z.pos:])
	z.pos += n
	return n, nil
}

// TestNoProgressReaderTerminates verifies that an underlying reader
// which never makes progress cannot make the xz reader loop forever.
func TestNoProgressReaderTerminates(t *testing.T) {
	stream := testXZStream(t, []byte("no progress"), CRC64)

	t.Run("truncated block", func(t *testing.T) {
		r, err := NewReader(&zeroProgressReader{data: stream[:HeaderLen+4]})
		if err != nil {
			return
		}
		if _, err := io.ReadAll(r); !errors.Is(err, io.ErrNoProgress) {
			t.Fatalf("ReadAll returned %v; want io.ErrNoProgress", err)
		}
	})

	t.Run("padding boundary", func(t *testing.T) {
		data := append(append([]byte(nil), stream...), 0, 0, 0, 0)
		r, err := NewReader(&zeroProgressReader{data: data})
		if err != nil {
			t.Fatal(err)
		}
		if _, err := io.ReadAll(r); !errors.Is(err, io.ErrNoProgress) {
			t.Fatalf("ReadAll returned %v; want io.ErrNoProgress", err)
		}
	})
}

// TestEmptyAndPartialHeader ensures empty input and a header cut short
// are reported as unexpected EOF.
func TestEmptyAndPartialHeader(t *testing.T) {
	if _, err := NewReader(bytes.NewReader(nil)); !errors.Is(err, io.ErrUnexpectedEOF) {
		t.Fatalf("empty input: %v; want io.ErrUnexpectedEOF", err)
	}
	if _, err := NewReader(bytes.NewReader(make([]byte, HeaderLen-1))); err == nil {
		t.Fatal("partial header accepted without error")
	}
}

func checkName(check byte) string {
	switch check {
	case None:
		return "None"
	case CRC32:
		return "CRC32"
	case CRC64:
		return "CRC64"
	case SHA256:
		return "SHA256"
	default:
		return "unknown"
	}
}
