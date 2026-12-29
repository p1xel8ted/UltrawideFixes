"""Validate non-interlaced 8-bit grayscale or RGB screenshots, with optional alpha."""
import struct
import zlib


def png_size(path):
    with path.open("rb") as stream:
        if stream.read(8) != b"\x89PNG\r\n\x1a\n":
            raise ValueError("expected a PNG capture")
        size = None
        decoder = zlib.decompressobj()
        decoded = 0
        while True:
            length, tag = struct.unpack(">I4s", stream.read(8))
            if stream.tell() + length > 192 * 1024 * 1024:
                raise ValueError("oversize PNG file")
            chunk = stream.read(length)
            crc, = struct.unpack(">I", stream.read(4))
            if zlib.crc32(chunk, zlib.crc32(tag)) != crc:
                raise ValueError("damaged PNG chunk")
            if size is None:
                if tag != b"IHDR" or len(chunk) != 13:
                    raise ValueError("missing PNG header")
                w, h, depth, color, compression, filtering, interlace = struct.unpack(">IIBBBBB", chunk)
                channels = {0: 1, 2: 3, 4: 2, 6: 4}.get(color)
                if not channels or depth != 8 or compression or filtering or interlace:
                    raise ValueError("expected non-interlaced 8-bit grayscale or RGB PNG")
                if not w or not h or max(w, h) > 16384 or w * h > 40_000_000:
                    raise ValueError("invalid or oversize PNG dimensions")
                size = w, h
                stride = 1 + w * channels  # One filter byte before each row.
                expected = h * stride
            elif tag == b"IDAT":
                try:
                    rows = decoder.decompress(chunk, expected - decoded + 1)
                except zlib.error as exc:
                    raise ValueError("invalid PNG image data") from exc
                if decoder.unused_data or decoded + len(rows) > expected:
                    raise ValueError("excess PNG image data")
                if any(f > 4 for f in rows[(-decoded) % stride::stride]):
                    raise ValueError("invalid PNG row filter")
                decoded += len(rows)
            elif tag == b"IEND":
                if length or not decoder.eof or decoded != expected or stream.read(1):
                    raise ValueError("incomplete PNG")
                return size
