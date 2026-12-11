// Copyright 2026 Ulrich Kunitz. All rights reserved.
// Use of this source code is governed by a BSD-style
// license that can be found in the LICENSE file.

package xz

import (
	"bytes"
	"io"
	"testing"
)

// buildXZ compresses payload into a single-stream XZ container.
func buildXZ(t *testing.T, payload []byte) []byte {
	t.Helper()
	var buf bytes.Buffer
	w, err := NewWriter(&buf)
	if err != nil {
		t.Fatal(err)
	}
	if _, err = w.Write(payload); err != nil {
		t.Fatal(err)
	}
	if err = w.Close(); err != nil {
		t.Fatal(err)
	}
	return buf.Bytes()
}

// findLZMA2ChunkHeader locates the first compressed LZMA2 chunk header
// inside an XZ block by scanning for the LRND/LRN/LR/L control byte
// pattern after the block header.
func findLZMA2ChunkHeader(t *testing.T, data []byte) int {
	t.Helper()
	// Stream header is 12 bytes; block header starts there. The block
	// header length is encoded in its first byte.
	bhLen := (int(data[HeaderLen]) + 1) * 4
	off := HeaderLen + bhLen
	for off+5 < len(data) {
		h := data[off]
		if h&0x80 != 0 {
			return off
		}
		if h == 0x01 || h == 0x02 {
			u := int(data[off+1])<<8 | int(data[off+2])
			off += 3 + u + 1
			continue
		}
		off++
	}
	t.Fatal("no LZMA2 chunk header found")
	return -1
}

// TestXZRejectsCorruptLZMA2Chunk tampers with the compressed size of an
// LZMA2 chunk embedded in an XZ block and requires the reader to fail
// instead of accepting smuggled content.
func TestXZRejectsCorruptLZMA2Chunk(t *testing.T) {
	payload := bytes.Repeat([]byte("container corruption probe. "), 100)
	data := buildXZ(t, payload)

	off := findLZMA2ChunkHeader(t, data)
	cOff := off + 3
	cField := int(data[cOff])<<8 | int(data[cOff+1])
	payloadEnd := off + 5 + cField + 1

	t.Run("inflated compressed size", func(t *testing.T) {
		bad := bytes.Clone(data)
		newField := cField + 1
		bad[cOff], bad[cOff+1] = byte(newField>>8), byte(newField)
		bad = append(bad[:payloadEnd],
			append([]byte{0x00}, bad[payloadEnd:]...)...)

		r, err := NewReader(bytes.NewReader(bad))
		if err != nil {
			t.Fatalf("NewReader: %v", err)
		}
		if _, err = io.ReadAll(r); err == nil {
			t.Fatal("XZ reader accepted a block with a corrupt LZMA2 chunk")
		}
	})

	t.Run("valid stream decodes", func(t *testing.T) {
		r, err := NewReader(bytes.NewReader(data))
		if err != nil {
			t.Fatal(err)
		}
		got, err := io.ReadAll(r)
		if err != nil || !bytes.Equal(got, payload) {
			t.Fatalf("valid stream: err=%v match=%v", err,
				bytes.Equal(got, payload))
		}
	})
}
