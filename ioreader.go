// Copyright 2014-2022 Ulrich Kunitz. All rights reserved.
// Use of this source code is governed by a BSD-style
// license that can be found in the LICENSE file.

package xz

import "io"

// noProgressLimit bounds the number of consecutive Read calls that
// deliver neither data nor an error. An io.Reader is permitted to
// return (0, nil) occasionally, but doing so forever would make the
// container loop without making progress. The same convention is used
// by lzma.ByteReader.
const noProgressLimit = 100

// progressReader wraps an io.Reader and turns an unbounded sequence of
// zero-byte, nil-error Read calls into io.ErrNoProgress. Reads that
// return data or a real error are forwarded unchanged, so a correctly
// blocking reader keeps blocking while a pathological reader cannot
// keep the decoder waiting forever.
type progressReader struct {
	r     io.Reader
	empty int
}

// Read implements io.Reader.
func (p *progressReader) Read(b []byte) (n int, err error) {
	n, err = p.r.Read(b)
	if n > 0 || err != nil {
		p.empty = 0
		return n, err
	}
	p.empty++
	if p.empty >= noProgressLimit {
		return 0, io.ErrNoProgress
	}
	return 0, nil
}

// newProgressReader wraps r so that repeated zero-progress reads fail
// instead of looping indefinitely. Readers that already guarantee
// progress are returned unchanged.
func newProgressReader(r io.Reader) io.Reader {
	if _, ok := r.(*progressReader); ok {
		return r
	}
	return &progressReader{r: r}
}
