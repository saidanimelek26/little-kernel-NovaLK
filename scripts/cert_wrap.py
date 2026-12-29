#!/usr/bin/env python3
"""Wrap cert2 in a stock MediaTek LK image around a newly built LK payload.

Usage (build):
    cert_wrap.py --stock certs/stock_lk_a.img --input build-fleur/lk-dtb.img \
        --out build-fleur/lk-wrap.img --mode wrap

Usage (check a finished image):
    cert_wrap.py --check build-fleur/lk-wrap.img

The stock image is the donor for the container layout and the cert1/cert2
certificates. Payloads are taken from the built lk-dtb image by partition
name. For every replaced partition whose digests changed, cert2 is rewritten
with the wrap layout: the original cert2 in a DER BIT STRING, followed by the
same certificate re-encoded with the new header/image SHA-256 digests.
Cert1 partitions and untouched partitions are kept byte for byte.

Based on the cert2 handling in sunset_MediaTek-LK (GPL-3.0).
"""

from __future__ import annotations

import argparse
import hashlib
import struct
import sys
from dataclasses import dataclass, field
from typing import List, Optional, Tuple

MAGIC = 0x58881688
EXT_MAGIC = 0x58891689
HEADER_STRUCT = 512
IMAGE_HASH_ALIGN = 16
IMAGE_HASH_INDEX = 10
HEADER_HASH_INDEX = 14
MAX_HEADER = 0x100000
MAX_PARTITIONS = 256


class WrapError(ValueError):
    pass


# --- DER helpers ---------------------------------------------------------

def der_len(length: int) -> bytes:
    if length < 0x80:
        return bytes([length])
    body = length.to_bytes((length.bit_length() + 7) // 8, "big")
    return bytes([0x80 | len(body)]) + body


def der_tlv(tag: bytes, content: bytes) -> bytes:
    return bytes(tag) + der_len(len(content)) + bytes(content)


def der_bitstring(payload: bytes) -> bytes:
    return der_tlv(b"\x03", b"\x00" + bytes(payload))


@dataclass(frozen=True)
class Tlv:
    tag: bytes
    first: int
    start: int
    content_start: int
    content_end: int
    end: int


def read_tlv(buf: bytes, pos: int, end: int) -> Tlv:
    if pos >= end:
        raise WrapError("unexpected end of DER data")
    start = pos
    first = buf[pos]
    pos += 1
    if first & 0x1F == 0x1F:
        while True:
            if pos >= end:
                raise WrapError("truncated DER tag")
            adv = buf[pos]
            pos += 1
            if not adv & 0x80:
                break
    tag = bytes(buf[start:pos])
    if pos >= end:
        raise WrapError("truncated DER length")
    lb = buf[pos]
    pos += 1
    if lb & 0x80:
        n = lb & 0x7F
        if n == 0 or n > 4 or pos + n > end:
            raise WrapError("invalid DER length")
        length = int.from_bytes(buf[pos:pos + n], "big")
        pos += n
    else:
        length = lb
    content_start = pos
    content_end = pos + length
    if content_end > end:
        raise WrapError("DER element exceeds its buffer")
    return Tlv(tag, first, start, content_start, content_end, content_end)


def der_children(buf: bytes, start: int, end: int) -> List[Tlv]:
    out = []
    pos = start
    while pos < end:
        node = read_tlv(buf, pos, end)
        out.append(node)
        pos = node.end
    if pos != end:
        raise WrapError("DER children do not tile their element")
    return out


def bitstring_octets(buf: bytes, node: Tlv) -> bytes:
    if node.first != 0x03:
        raise WrapError("expected DER BIT STRING")
    if node.content_end - node.content_start < 1:
        raise WrapError("empty DER BIT STRING")
    if buf[node.content_start] != 0:
        raise WrapError("unsupported BIT STRING unused-bits count")
    return bytes(buf[node.content_start + 1:node.content_end])


# --- cert2 ---------------------------------------------------------------

@dataclass
class Cert2:
    raw: bytes
    header_hash: bytes
    image_hash: bytes
    header_oid: bytes
    image_oid: bytes

    def matches(self, header_hash: bytes, image_hash: bytes) -> bool:
        return self.header_hash == header_hash and self.image_hash == image_hash

    def with_hashes(self, header_hash: bytes, image_hash: bytes) -> bytes:
        root = read_tlv(self.raw, 0, len(self.raw))
        if root.first != 0x30:
            raise WrapError("cert2 root is not a SEQUENCE")
        root_kids = der_children(self.raw, root.content_start, root.content_end)
        inner = root_kids[0]
        if inner.first != 0x30:
            raise WrapError("cert2 body is not a SEQUENCE")
        kids = der_children(self.raw, inner.content_start, inner.content_end)
        parts = []
        for idx, kid in enumerate(kids):
            if idx == IMAGE_HASH_INDEX:
                parts.append(der_bitstring(image_hash))
            elif idx == HEADER_HASH_INDEX:
                parts.append(der_bitstring(header_hash))
            else:
                parts.append(self.raw[kid.start:kid.end])
        new_inner = der_tlv(inner.tag, b"".join(parts))
        root_parts = [new_inner]
        for kid in root_kids[1:]:
            root_parts.append(self.raw[kid.start:kid.end])
        return der_tlv(root.tag, b"".join(root_parts))

    def override_block(self, header_hash: bytes, image_hash: bytes) -> bytes:
        content = (self.header_oid + der_bitstring(header_hash)
                   + self.image_oid + der_bitstring(image_hash))
        return der_tlv(b"\xA0", content)


def parse_cert2(raw: bytes) -> Cert2:
    raw = bytes(raw)
    root = read_tlv(raw, 0, len(raw))
    if root.first != 0x30:
        raise WrapError("cert2 root element is not a SEQUENCE")
    if root.end != len(raw):
        raise WrapError("trailing data after cert2 certificate")
    kids = der_children(raw, root.content_start, root.content_end)
    inner = kids[0]
    if inner.first != 0x30:
        raise WrapError("cert2 body element is not a SEQUENCE")
    fields = der_children(raw, inner.content_start, inner.content_end)
    if len(fields) <= HEADER_HASH_INDEX:
        raise WrapError("cert2 body has too few fields")
    img_oid = fields[IMAGE_HASH_INDEX - 1]
    hdr_oid = fields[HEADER_HASH_INDEX - 1]
    if img_oid.first != 0x06 or hdr_oid.first != 0x06:
        raise WrapError("cert2 hash OID fields are missing")
    image_hash = bitstring_octets(raw, fields[IMAGE_HASH_INDEX])
    header_hash = bitstring_octets(raw, fields[HEADER_HASH_INDEX])
    if len(image_hash) != 32 or len(header_hash) != 32:
        raise WrapError("cert2 digest sizes are not SHA-256")
    return Cert2(raw, header_hash, image_hash,
                 raw[hdr_oid.start:hdr_oid.end], raw[img_oid.start:img_oid.end])


def underlying_cert2(raw: bytes) -> Optional[Cert2]:
    if not raw:
        return None
    try:
        node = read_tlv(raw, 0, len(raw))
    except WrapError:
        return None
    try:
        if node.first == 0x03:
            return parse_cert2(bitstring_octets(raw, node))
        if node.first == 0xA0:
            return parse_cert2(raw[node.end:])
    except WrapError:
        return None
    return None


def build_bypass(cert: Cert2, header_hash: bytes, image_hash: bytes, mode: str) -> bytes:
    if mode == "wrap":
        return der_bitstring(cert.raw) + cert.with_hashes(header_hash, image_hash)
    if mode == "override":
        return cert.override_block(header_hash, image_hash) + cert.raw
    raise WrapError("unsupported mode: %r" % (mode,))


def check_bypass(original_raw: bytes, bypassed: bytes, header_hash: bytes,
                 image_hash: bytes, mode: str) -> bool:
    original = parse_cert2(original_raw)
    if mode == "wrap":
        node = read_tlv(bypassed, 0, len(bypassed))
        if node.first != 0x03:
            return False
        if bitstring_octets(bypassed, node) != original_raw:
            return False
        return parse_cert2(bypassed[node.end:]).matches(header_hash, image_hash)
    if mode == "override":
        node = read_tlv(bypassed, 0, len(bypassed))
        if node.first != 0xA0:
            return False
        if bypassed[:node.end] != original.override_block(header_hash, image_hash):
            return False
        return bypassed[node.end:] == original_raw
    return False


# --- MKIMG container -----------------------------------------------------

def u32(buf: bytes, off: int) -> int:
    return struct.unpack_from("<I", buf, off)[0]


def put_u32(buf: bytearray, off: int, value: int) -> None:
    struct.pack_into("<I", buf, off, value & 0xFFFFFFFF)


def align_up(value: int, alignment: int) -> int:
    if alignment <= 1:
        return value
    return (value + alignment - 1) & ~(alignment - 1)


@dataclass
class CertPart:
    name: str
    cert_type: str
    header_raw: bytes
    alignment: int
    is_extended: bool
    list_end: int
    data: bytes


@dataclass
class Part:
    name: str
    header_raw: bytes
    is_extended: bool
    alignment: int
    list_end: int
    data: bytes
    certs: List[CertPart] = field(default_factory=list)

    def cert(self, cert_type: str) -> Optional[CertPart]:
        for c in self.certs:
            if c.cert_type == cert_type:
                return c
        return None


@dataclass
class Image:
    partitions: List[Part]
    trailing: bytes

    def partition_ends(self) -> List[int]:
        # list_end value serialize() writes for each partition header
        out = []
        last = len(self.partitions) - 1
        for idx, part in enumerate(self.partitions):
            out.append(1 if idx == last and not part.certs else 0)
        return out

    def hashes(self, index: int, data: bytes) -> Tuple[bytes, bytes]:
        part = self.partitions[index]
        header = emit_header(part.header_raw, len(data), part.is_extended,
                             self.partition_ends()[index])
        header_hash = hashlib.sha256(header[:HEADER_STRUCT]).digest()
        padded = data + b"\x00" * ((-len(data)) % IMAGE_HASH_ALIGN)
        return header_hash, hashlib.sha256(padded).digest()

    def serialize(self, include_trailing: bool = True) -> bytes:
        out = bytearray()
        last = len(self.partitions) - 1
        ends = self.partition_ends()
        for idx, part in enumerate(self.partitions):
            out += emit_record(part.header_raw, part.data, part.alignment,
                               part.is_extended, ends[idx])
            for c_idx, cert in enumerate(part.certs):
                c_end = 1 if idx == last and c_idx == len(part.certs) - 1 else 0
                out += emit_record(cert.header_raw, cert.data, cert.alignment,
                                   cert.is_extended, c_end)
        if include_trailing:
            out += self.trailing
        return bytes(out)


def emit_header(header_raw: bytes, data_size: int, is_extended: bool,
                list_end: int) -> bytes:
    buf = bytearray(header_raw)
    put_u32(buf, 4, data_size)
    if is_extended:
        put_u32(buf, 72, data_size >> 32)
    put_u32(buf, 64, list_end)
    return bytes(buf)


def emit_record(header_raw: bytes, data: bytes, alignment: int,
                is_extended: bool, list_end: int) -> bytes:
    header = emit_header(header_raw, len(data), is_extended, list_end)
    pad = (-len(data)) % alignment if alignment > 1 else 0
    return header + data + b"\x00" * pad


def parse_image(raw: bytes) -> Image:
    if len(raw) < HEADER_STRUCT or u32(raw, 0) != MAGIC:
        raise WrapError("input is not an MKIMG image")
    partitions: List[Part] = []
    last_part: Optional[Part] = None
    pos = 0
    consumed = 0
    for _ in range(MAX_PARTITIONS):
        if pos + HEADER_STRUCT > len(raw) or u32(raw, pos) != MAGIC:
            break
        dsize = u32(raw, pos + 4)
        name = raw[pos + 8:pos + 40].split(b"\x00", 1)[0].decode("ascii", "replace").strip()
        ext_magic = u32(raw, pos + 48)
        hdr_field = u32(raw, pos + 52)
        list_end = u32(raw, pos + 64)
        align_field = u32(raw, pos + 68)
        dsize_ext = u32(raw, pos + 72)
        is_extended = ext_magic == EXT_MAGIC
        if is_extended:
            if hdr_field < HEADER_STRUCT or hdr_field > MAX_HEADER:
                raise WrapError("bad extended header size on %r" % (name,))
            header_size = hdr_field
            data_size = ((dsize_ext << 32) | dsize) if dsize_ext != 0xFFFFFFFF else dsize
            alignment = align_field if 1 < align_field <= MAX_HEADER else 1
        else:
            header_size = HEADER_STRUCT
            data_size = dsize
            alignment = 8
        data_off = pos + header_size
        data_end = data_off + data_size
        if data_end > len(raw):
            raise WrapError("partition %r declares %d bytes past end of file" % (name, data_size))
        chunk = bytes(raw[data_off:data_end])
        header_raw = bytes(raw[pos:pos + header_size])
        aligned_end = align_up(data_end, alignment)

        low = name.lower()
        if low.startswith("cert"):
            if last_part is None:
                raise WrapError("certificate partition before any data partition")
            cert_type = "cert2" if low.startswith("cert2") else "cert1" if low.startswith("cert1") else "cert"
            last_part.certs.append(CertPart(name, cert_type, header_raw, alignment,
                                            is_extended, list_end, chunk))
        else:
            if any(p.name == name for p in partitions):
                raise WrapError("duplicate partition %r" % (name,))
            last_part = Part(name, header_raw, is_extended, alignment, list_end, chunk)
            partitions.append(last_part)

        consumed = aligned_end
        if is_extended and (list_end & 0xFFFFFFFF) == 1:
            break
        pos = aligned_end

    if not partitions:
        raise WrapError("no MKIMG partitions found")
    trailing = bytes(raw[consumed:]) if consumed < len(raw) else b""
    return Image(partitions, trailing)


# --- verify --------------------------------------------------------------

def verify_output(raw: bytes, expected_payloads, original_cert2, original_cert1, mode) -> List[str]:
    errors = []
    image = parse_image(raw)
    names = [p.name for p in image.partitions]
    if names != list(expected_payloads.keys()):
        errors.append("partition list changed: %r" % (names,))
        return errors
    for idx, part in enumerate(image.partitions):
        if part.data != expected_payloads[part.name]:
            errors.append("%s: payload does not match built input" % (part.name,))
        cert1 = part.cert("cert1")
        if cert1 is not None and cert1.data != original_cert1.get(part.name):
            errors.append("%s: cert1 was modified" % (part.name,))
        cert2 = part.cert("cert2")
        if cert2 is None:
            continue
        orig = original_cert2.get(part.name)
        if orig is None:
            continue
        header_hash, image_hash = image.hashes(idx, part.data)
        try:
            plain = parse_cert2(cert2.data)
        except WrapError:
            plain = None
        if plain is not None and plain.matches(header_hash, image_hash):
            continue
        try:
            if not check_bypass(orig, cert2.data, header_hash, image_hash, mode):
                errors.append("%s: cert2 %s structure does not verify" % (part.name, mode))
        except WrapError as exc:
            errors.append("%s: cert2 check failed: %s" % (part.name, exc))
    return errors


# --- commands ------------------------------------------------------------

def cmd_build(stock_path: str, input_path: str, out_path: str, mode: str) -> int:
    with open(stock_path, "rb") as fh:
        stock_raw = fh.read()
    with open(input_path, "rb") as fh:
        built_raw = fh.read()

    stock = parse_image(stock_raw)
    built = parse_image(built_raw)
    built_payloads = {p.name: p.data for p in built.partitions}
    stock_names = [p.name for p in stock.partitions]
    for name in built_payloads:
        if name not in stock_names:
            print("error: built partition %r is not in the stock image" % (name,), file=sys.stderr)
            return 1

    original_cert2 = {}
    original_cert1 = {}
    for idx, part in enumerate(stock.partitions):
        c2 = part.cert("cert2")
        c1 = part.cert("cert1")
        if c1 is not None:
            original_cert1[part.name] = c1.data
        if c2 is None:
            continue
        original_cert2[part.name] = c2.data
        # the donor must be the clean official image
        try:
            cert = parse_cert2(c2.data)
        except WrapError as exc:
            print("error: stock %s cert2 does not parse: %s" % (part.name, exc), file=sys.stderr)
            return 1
        hh, ih = stock.hashes(idx, part.data)
        if not cert.matches(hh, ih):
            print("error: stock %s cert2 does not match the stock partition; "
                  "the donor image is not a clean official image" % (part.name,), file=sys.stderr)
            return 1

    lines = []
    for idx, part in enumerate(stock.partitions):
        if part.name not in built_payloads:
            lines.append("%s: kept from stock (%d B)" % (part.name, len(part.data)))
            continue
        new_data = built_payloads[part.name]
        c2 = part.cert("cert2")
        if c2 is None:
            print("error: partition %s has no cert2 to wrap" % (part.name,), file=sys.stderr)
            return 1
        cert = parse_cert2(c2.data)
        part.data = new_data
        hh, ih = stock.hashes(idx, new_data)
        if cert.matches(hh, ih):
            lines.append("%s: payload replaced (%d B), cert2 already matches" % (part.name, len(new_data)))
        else:
            new_cert2 = build_bypass(cert, hh, ih, mode)
            if not check_bypass(cert.raw, new_cert2, hh, ih, mode):
                print("error: %s cert2 %s build does not verify" % (part.name, mode), file=sys.stderr)
                return 1
            lines.append("%s: payload replaced (%d B), cert2 %s %d -> %d B"
                         % (part.name, len(new_data), mode, len(c2.data), len(new_cert2)))
            c2.data = new_cert2

    core = stock.serialize(include_trailing=False)
    if stock.trailing and not any(stock.trailing):
        if len(core) <= len(stock_raw):
            out_raw = core + b"\x00" * (len(stock_raw) - len(core))
        else:
            out_raw = core
    else:
        out_raw = core + stock.trailing

    expected = {p.name: p.data for p in stock.partitions}
    errors = verify_output(out_raw, expected, original_cert2, original_cert1, mode)
    if errors:
        for err in errors:
            print("error: output verification failed: %s" % (err,), file=sys.stderr)
        return 1

    tmp_path = out_path + ".tmp"
    with open(tmp_path, "wb") as fh:
        fh.write(out_raw)
    import os
    os.replace(tmp_path, out_path)

    for line in lines:
        print(line)
    print("stock sha256: %s" % (hashlib.sha256(stock_raw).hexdigest(),))
    print("output: %s (%d B, sha256 %s)" % (out_path, len(out_raw), hashlib.sha256(out_raw).hexdigest()))
    return 0


def cmd_check(path: str) -> int:
    with open(path, "rb") as fh:
        raw = fh.read()
    try:
        image = parse_image(raw)
    except WrapError as exc:
        print("FAIL: %s" % (exc,))
        return 1
    failed = False
    for idx, part in enumerate(image.partitions):
        cert1 = part.cert("cert1")
        cert2 = part.cert("cert2")
        c1_state = "cert1 present" if cert1 is not None else "no cert1"
        if cert2 is None:
            print("%s: no cert2 (%s)" % (part.name, c1_state))
            continue
        hh, ih = image.hashes(idx, part.data)
        try:
            cert = parse_cert2(cert2.data)
        except WrapError:
            cert = None
        if cert is not None and cert.matches(hh, ih):
            print("%s: cert2 matches (%d B), %s" % (part.name, len(cert2.data), c1_state))
            continue
        base = underlying_cert2(cert2.data)
        if base is None:
            print("%s: FAIL cert2 does not parse and has no wrapped original" % (part.name,))
            failed = True
            continue
        mode = "wrap" if cert2.data[:1] == b"\x03" else "override"
        try:
            ok = check_bypass(base.raw, cert2.data, hh, ih, mode)
        except WrapError as exc:
            ok = False
            print("%s: FAIL cert2 check: %s" % (part.name, exc))
            failed = True
            continue
        if ok:
            print("%s: cert2 %s (%d B), %s" % (part.name, mode, len(cert2.data), c1_state))
        else:
            print("%s: FAIL cert2 %s does not match partition hashes" % (part.name, mode))
            failed = True
    return 1 if failed else 0


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description="cert2 wrap for a built MediaTek LK image")
    parser.add_argument("--stock", help="official stock LK image (cert donor)")
    parser.add_argument("--input", help="built LK image (lk-dtb.img) with the new payloads")
    parser.add_argument("--out", help="wrapped output image")
    parser.add_argument("--mode", choices=("wrap", "override"), default="wrap")
    parser.add_argument("--check", metavar="IMAGE", help="verify an image and exit")
    args = parser.parse_args(argv)

    if args.check:
        try:
            return cmd_check(args.check)
        except (WrapError, OSError) as exc:
            print("error: %s" % (exc,), file=sys.stderr)
            return 1
    if not args.stock or not args.input or not args.out:
        parser.error("--stock, --input and --out are required (or use --check)")
    try:
        return cmd_build(args.stock, args.input, args.out, args.mode)
    except (WrapError, OSError) as exc:
        print("error: %s" % (exc,), file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
