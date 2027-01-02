#!/usr/bin/env python3
import argparse
import sys
from pathlib import Path


def load_or_create_key(key_path, force):
    from cryptography.hazmat.primitives import serialization
    from cryptography.hazmat.primitives.asymmetric import rsa

    if key_path.exists() and not force:
        private_key = serialization.load_pem_private_key(
            key_path.read_bytes(), password=None)
        return private_key, False

    private_key = rsa.generate_private_key(
        public_exponent=65537, key_size=2048)
    pem = private_key.private_bytes(
        serialization.Encoding.PEM,
        serialization.PrivateFormat.PKCS8,
        serialization.NoEncryption())
    key_path.parent.mkdir(parents=True, exist_ok=True)
    key_path.write_bytes(pem)
    return private_key, True


def write_header(private_key, header_path):
    modulus = private_key.public_key().public_numbers().n.to_bytes(256, "big")

    lines = [
        "#ifndef __CUSTOM_AVBKEY__",
        "#define __CUSTOM_AVBKEY__",
        "#define CUSTOM_AVB_PUBK_SZ 256",
    ]
    for offset in range(0, len(modulus), 16):
        chunk = modulus[offset:offset + 16]
        values = ", ".join("0x%02X" % byte for byte in chunk)
        suffix = ", \\" if offset + 16 < len(modulus) else ""
        lines.append("#define CUSTOM_AVB_PUBK   " + values + suffix
                     if offset == 0 else "                    " + values + suffix)
    lines.append("#endif /* __CUSTOM_AVBKEY__ */")

    header_path.parent.mkdir(parents=True, exist_ok=True)
    header_path.write_text("\n".join(lines) + "\n")


def main():
    root = Path(__file__).resolve().parent.parent

    parser = argparse.ArgumentParser()
    parser.add_argument("--key", type=Path,
                        default=root / "certs" / "custom_avb_rsa2048.pem")
    parser.add_argument("--header", type=Path,
                        default=root / "platform" / "common" / "avb"
                        / "avb_hal" / "custom_avbkey.h")
    parser.add_argument("--force", action="store_true",
                        help="discard an existing key and generate a new one")
    args = parser.parse_args()

    try:
        private_key, created = load_or_create_key(args.key, args.force)
    except ImportError:
        sys.exit("cryptography package is required: pip install cryptography")

    numbers = private_key.public_key().public_numbers()
    if private_key.key_size != 2048 or numbers.e != 65537:
        sys.exit("key must be RSA2048 with public exponent 65537")

    write_header(private_key, args.header)

    if created:
        print("generated key: %s" % args.key)
    else:
        print("existing key: %s" % args.key)
    print("wrote header: %s" % args.header)


if __name__ == "__main__":
    main()
