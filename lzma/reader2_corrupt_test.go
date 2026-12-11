// Copyright 2026 Ulrich Kunitz. All rights reserved.
// Use of this source code is governed by a BSD-style
// license that can be found in the LICENSE file.

package lzma

import (
	"bytes"
	"errors"
	"io"
	"math/rand"
	"testing"

	"github.com/ulikunitz/xz/internal/randtxt"
)

// buildLZMA2 compresses payload with the LZMA2 writer and returns a
// stream that contains at least one compressed chunk and an EOS chunk.
func buildLZMA2(t *testing.T, payload []byte, flush bool) []byte {
	t.Helper()
	var buf bytes.Buffer
	w, err := NewWriter2(&buf)
	if err != nil {
		t.Fatal(err)
	}
	if _, err = w.Write(payload); err != nil {
		t.Fatal(err)
	}
	if flush {
		if err = w.Flush(); err != nil {
			t.Fatal(err)
		}
	}
	if err = w.Close(); err != nil {
		t.Fatal(err)
	}
	return buf.Bytes()
}

// firstCompressedChunk parses the header of the first compressed LZMA2
// chunk in data and returns the header length and the end offset of the
// compressed payload.
func firstCompressedChunk(t *testing.T, data []byte) (hdrLen, end int) {
	t.Helper()
	h := data[0]
	if h&0x80 == 0 {
		t.Fatalf("first chunk not compressed: %#x", h)
	}
	c := int(uint16BE(data[3:5])) + 1
	hdrLen = headerLen(headerChunkTypeMust(t, h))
	return hdrLen, hdrLen + c
}

func headerChunkTypeMust(t *testing.T, h byte) chunkType {
	t.Helper()
	c, err := headerChunkType(h)
	if err != nil {
		t.Fatal(err)
	}
	return c
}

// decodeReader2 runs a full decode and returns the output and the error.
func decodeReader2(t *testing.T, data []byte, strict bool) ([]byte, error) {
	t.Helper()
	r, err := Reader2Config{Strict: strict}.NewReader2(bytes.NewReader(data))
	if err != nil {
		return nil, err
	}
	return io.ReadAll(r)
}

// lzma2Corpus returns a compressible payload that produces compressed
// LZMA2 chunks.
func lzma2Corpus() []byte {
	return bytes.Repeat([]byte("the quick brown fox jumps over the lazy dog. "),
		200)
}

// TestReader2RejectsInflatedCompressedSize ensures that a chunk whose
// header declares more compressed bytes than the range decoder consumes
// is reported as corrupt. The extra byte must not be silently skipped or
// interpreted as another chunk.
func TestReader2RejectsInflatedCompressedSize(t *testing.T) {
	data := buildLZMA2(t, lzma2Corpus(), false)
	_, end := firstCompressedChunk(t, data)

	bad := bytes.Clone(data)
	// Increase the compressed-size field by one and insert a filler byte
	// at the end of the compressed payload.
	cField := int(uint16BE(bad[3:5])) + 1
	bad[3], bad[4] = byte(cField>>8), byte(cField)
	insertAt := end
	bad = append(bad[:insertAt], append([]byte{0x00}, bad[insertAt:]...)...)

	if _, err := decodeReader2(t, bad, true); !errors.Is(err, errChunkData) {
		t.Fatalf("inflated compressed size: got %v; want %v", err, errChunkData)
	}
	// Same verdict without strict mode: the defect is inside a chunk,
	// not after the EOS.
	if _, err := decodeReader2(t, bad, false); !errors.Is(err, errChunkData) {
		t.Fatalf("inflated compressed size (non-strict): got %v; want %v",
			err, errChunkData)
	}
}

// TestReader2RejectsHiddenChunk hides a complete second chunk inside the
// declared compressed size of the first chunk. The decoder must not
// produce only the first chunk's output while swallowing the rest.
func TestReader2RejectsHiddenChunk(t *testing.T) {
	var buf bytes.Buffer
	w, err := NewWriter2(&buf)
	if err != nil {
		t.Fatal(err)
	}
	if _, err = w.Write(bytes.Repeat([]byte("A"), 64)); err != nil {
		t.Fatal(err)
	}
	if err = w.Flush(); err != nil {
		t.Fatal(err)
	}
	if _, err = w.Write(bytes.Repeat([]byte("B"), 64)); err != nil {
		t.Fatal(err)
	}
	if err = w.Close(); err != nil {
		t.Fatal(err)
	}
	twoChunks := buf.Bytes()

	hdrLen, firstEnd := firstCompressedChunk(t, twoChunks)
	second := twoChunks[firstEnd:]
	// Locate the end of the second chunk (just before the EOS byte).
	secondEnd := len(second) - 1
	blob := second[:secondEnd]

	bad := bytes.Clone(twoChunks[:firstEnd])
	cField := (firstEnd - hdrLen) + len(blob) - 1
	bad[3], bad[4] = byte(cField>>8), byte(cField)
	bad = append(bad, 0x00) // EOS

	want := bytes.Repeat([]byte("A"), 64)
	want = append(want, bytes.Repeat([]byte("B"), 64)...)
	if _, err := decodeReader2(t, bad, true); err == nil {
		t.Fatalf("hidden chunk accepted; output would drop the second chunk")
	} else if !errors.Is(err, errChunkData) {
		t.Fatalf("hidden chunk: got %v; want %v", err, errChunkData)
	}

	// The untouched stream still decodes to the full payload.
	got, err := decodeReader2(t, twoChunks, true)
	if err != nil || !bytes.Equal(got, want) {
		t.Fatalf("valid two-chunk stream: err=%v match=%v", err,
			bytes.Equal(got, want))
	}
}

// TestReader2RejectsShrunkUncompressedSize checks that a chunk whose
// declared uncompressed size is smaller than what the encoded data
// produces is rejected.
func TestReader2RejectsShrunkUncompressedSize(t *testing.T) {
	data := buildLZMA2(t, lzma2Corpus(), false)
	bad := bytes.Clone(data)
	u := uint16BE(bad[1:3])
	if u == 0 {
		t.Fatal("test setup needs a nonzero low uncompressed-size field")
	}
	bad[2]--

	if _, err := decodeReader2(t, bad, true); err == nil {
		t.Fatal("shrunk uncompressed size accepted")
	}
}

// TestReader2RejectsTruncatedChunk verifies that a chunk whose payload is
// cut short before the declared uncompressed size is produced reports
// corruption rather than a successful zero-byte decode.
func TestReader2RejectsTruncatedChunk(t *testing.T) {
	data := buildLZMA2(t, lzma2Corpus(), false)
	hdrLen, _ := firstCompressedChunk(t, data)
	// Keep the header and just three payload bytes (the range decoder
	// initialization) while the header declares a much larger payload.
	bad := bytes.Clone(data[:hdrLen+3])

	got, err := decodeReader2(t, bad, true)
	if err == nil {
		t.Fatalf("truncated chunk accepted, decoded %d bytes", len(got))
	}
	if !errors.Is(err, errChunkData) && !errors.Is(err, io.ErrUnexpectedEOF) {
		t.Fatalf("truncated chunk: got %v; want %v or %v",
			err, errChunkData, io.ErrUnexpectedEOF)
	}
}

// TestReader2RejectsDataAfterEOS checks strict handling of bytes that
// follow the end-of-stream chunk, and that embedded (non-strict) mode
// tolerates them for XZ block padding.
func TestReader2RejectsDataAfterEOS(t *testing.T) {
	data := buildLZMA2(t, lzma2Corpus(), false)
	bad := append(bytes.Clone(data), 0x42)

	if _, err := decodeReader2(t, bad, true); !errors.Is(err, errTrailingData) {
		t.Fatalf("strict: got %v; want %v", err, errTrailingData)
	}
	if _, err := decodeReader2(t, bad, false); err != nil {
		t.Fatalf("non-strict mode must tolerate trailing bytes: %v", err)
	}
}

// TestReader2RejectsOversizedHeaderFields exercises the LZMA2 format
// limits for the declared chunk sizes.
func TestReader2RejectsOversizedHeaderFields(t *testing.T) {
	data := buildLZMA2(t, lzma2Corpus(), false)

	t.Run("compressed", func(t *testing.T) {
		bad := bytes.Clone(data)
		bad[3], bad[4] = 0xff, 0xff
		if _, err := decodeReader2(t, bad, true); !errors.Is(err, errChunkSize) &&
			!errors.Is(err, errChunkData) {
			t.Fatalf("got %v; want a chunk size/data error", err)
		}
	})

	t.Run("uncompressed", func(t *testing.T) {
		bad := bytes.Clone(data)
		bad[0] = (bad[0] & 0xe0) | 0x1f
		bad[1], bad[2] = 0xff, 0xff
		if _, err := decodeReader2(t, bad, true); err == nil {
			t.Fatal("2 MiB uncompressed-size field accepted")
		}
	})
}

// TestReader2RejectsEOSMarkerInChunk wraps the range-coded body of a
// classic LZMA stream (which ends in an EOS marker) into an LZMA2 chunk
// and verifies that the forbidden termination is rejected.
func TestReader2RejectsEOSMarkerInChunk(t *testing.T) {
	var lbuf bytes.Buffer
	lw, err := NewWriter(&lbuf)
	if err != nil {
		t.Fatal(err)
	}
	payload := []byte("hello eos")
	if _, err = lw.Write(payload); err != nil {
		t.Fatal(err)
	}
	if err = lw.Close(); err != nil {
		t.Fatal(err)
	}
	lzma1 := lbuf.Bytes()
	body, props := lzma1[13:], lzma1[0]
	usize := uint32(len(payload))
	csize := uint32(len(body))
	hdr := []byte{
		0xe0 | byte(usize>>16),
		byte(usize >> 8), byte(usize),
		byte(csize >> 8), byte(csize),
		props,
	}
	stream := append(append(hdr, body...), 0x00)

	if _, err := decodeReader2(t, stream, true); !errors.Is(err, errChunkEOS) {
		t.Fatalf("got %v; want %v", err, errChunkEOS)
	}
}

// TestReader2StrictRoundTrip ensures valid streams keep decoding
// correctly, including multi-chunk and uncompressed chunks.
func TestReader2StrictRoundTrip(t *testing.T) {
	cases := map[string][]byte{
		"small": []byte("hello"),
		"text":  bytes.Repeat([]byte("Lorem ipsum dolor sit amet. "), 500),
		"incompressible": bytes.Repeat([]byte{
			0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
			0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
		}, 200),
	}
	for name, payload := range cases {
		t.Run(name, func(t *testing.T) {
			for _, flush := range []bool{false, true} {
				data := buildLZMA2(t, payload, flush)
				got, err := decodeReader2(t, data, true)
				if err != nil {
					t.Fatalf("flush=%v: %v", flush, err)
				}
				if !bytes.Equal(got, payload) {
					t.Fatalf("flush=%v: output mismatch", flush)
				}
			}
		})
	}
}

// TestReader2NoPanicOnGarbage feeds random and truncated bytes to the
// reader and requires errors instead of panics.
func TestReader2NoPanicOnGarbage(t *testing.T) {
	streams := [][]byte{
		nil,
		{0x03},
		{0x7f},
		{0xe0},
		{0xe0, 0x00, 0x05},
		{0xe0, 0x00, 0x05, 0x00, 0x02},
		{0x01, 0x00, 0x04, 'A'},
		{0x02, 0x00, 0x00},
		{0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
	}
	for i, s := range streams {
		func() {
			defer func() {
				if r := recover(); r != nil {
					t.Fatalf("case %d panicked: %v", i, r)
				}
			}()
			r, err := NewReader2(bytes.NewReader(s))
			if err != nil {
				return
			}
			_, _ = io.Copy(io.Discard, r)
		}()
	}
}

// BenchmarkReader2 measures LZMA2 decoding throughput on text-like data.
func BenchmarkReader2(b *testing.B) {
	const (
		seed = 49
		size = 1 << 20
	)
	r := io.LimitReader(randtxt.NewReader(rand.NewSource(seed)), size)
	txt, err := io.ReadAll(r)
	if err != nil {
		b.Fatalf("ReadAll error %s", err)
	}
	var buf bytes.Buffer
	w, err := NewWriter2(&buf)
	if err != nil {
		b.Fatalf("NewWriter2 error %s", err)
	}
	if _, err = w.Write(txt); err != nil {
		b.Fatalf("w.Write error %s", err)
	}
	if err = w.Close(); err != nil {
		b.Fatalf("w.Close error %s", err)
	}
	data := buf.Bytes()
	b.SetBytes(int64(len(txt)))
	b.ResetTimer()
	for i := 0; i < b.N; i++ {
		lr, err := NewReader2(bytes.NewReader(data))
		if err != nil {
			b.Fatalf("NewReader2 error %s", err)
		}
		if _, err = io.Copy(io.Discard, lr); err != nil {
			b.Fatalf("Copy error %s", err)
		}
	}
}
