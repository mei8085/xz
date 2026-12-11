// Copyright 2026 Ulrich Kunitz. All rights reserved.
// Use of this source code is governed by a BSD-style
// license that can be found in the LICENSE file.

package lzma

import (
	"errors"
	"io"
)

// Errors returned when an LZMA2 chunk violates the format constraints of
// the XZ specification. xz-utils rejects streams with these defects.
var (
	// errChunkSize indicates that a chunk header declares a size outside
	// the range permitted by the LZMA2 format.
	errChunkSize = errors.New("lzma: LZMA2 chunk size out of range")
	// errChunkData indicates that the actual compressed data of an LZMA2
	// chunk is inconsistent with the sizes declared in its header.
	errChunkData = errors.New("lzma: LZMA2 chunk data is corrupt")
	// errChunkEOS indicates that a compressed LZMA2 chunk ends with an
	// LZMA end-of-stream marker. LZMA2 chunks must terminate by producing
	// exactly their declared uncompressed size.
	errChunkEOS = errors.New("lzma: LZMA2 chunk must not contain an end-of-stream marker")
	// errTrailingData indicates data following the end-of-stream chunk
	// of a standalone LZMA2 stream.
	errTrailingData = errors.New("lzma: unexpected data after LZMA2 end-of-stream chunk")
)

// errLimitedEOF is returned by limitedByteReader when the compressed
// payload declared by an LZMA2 chunk header has been consumed. It must be
// distinct from io.EOF so the LZMA decoder can tell a truncated LZMA2
// chunk apart from the end of a classic LZMA stream.
var errLimitedEOF = errors.New("lzma: end of declared LZMA2 chunk data")

// limitedByteReader restricts the bytes available from an underlying
// reader and keeps track of the bytes that haven't been consumed yet.
//
// It is used to present exactly the compressed payload of an LZMA2 chunk
// to the range decoder, so the reader can verify that the compressed size
// declared in the chunk header matches the actual encoded content.
type limitedByteReader struct {
	r      io.Reader
	remain int64
	one    [1]byte
}

// newLimitedByteReader creates a limitedByteReader that serves at most n
// bytes from r.
func newLimitedByteReader(r io.Reader, n int64) *limitedByteReader {
	return &limitedByteReader{r: r, remain: n}
}

// ReadByte returns the next byte. errLimitedEOF is returned when the
// declared number of bytes has been consumed. When the underlying source
// ends earlier, io.ErrUnexpectedEOF is returned.
func (r *limitedByteReader) ReadByte() (b byte, err error) {
	if r.remain <= 0 {
		return 0, errLimitedEOF
	}
	n, err := io.ReadFull(r.r, r.one[:])
	if n == 1 {
		r.remain--
		return r.one[0], nil
	}
	if err == io.EOF || err == io.ErrUnexpectedEOF {
		// The underlying source ended before the declared chunk data
		// has been delivered.
		return 0, io.ErrUnexpectedEOF
	}
	return 0, err
}

// remaining reports the number of declared bytes not yet consumed.
func (r *limitedByteReader) remaining() int64 { return r.remain }
