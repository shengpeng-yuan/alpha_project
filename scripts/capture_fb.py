#!/usr/bin/env python3
"""抓取开发板 framebuffer 保存为 PNG，用于远程确认界面。

用法:
    python scripts/capture_fb.py --board-ip 192.168.0.112 --out screen.png
"""
import argparse

import paramiko
from cryptography.hazmat.primitives import hashes
from PIL import Image

paramiko.Transport._preferred_keys = ("ssh-rsa",) + tuple(
    k for k in paramiko.Transport._preferred_keys if k != "ssh-rsa")
paramiko.Transport._preferred_kex = tuple(paramiko.Transport._preferred_kex) + (
    "diffie-hellman-group14-sha1",
    "diffie-hellman-group-exchange-sha1",
    "diffie-hellman-group1-sha1",
)
paramiko.Transport._key_info["ssh-rsa"] = paramiko.RSAKey
paramiko.RSAKey.HASHES["ssh-rsa"] = hashes.SHA1


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--board-ip", required=True)
    parser.add_argument("--user", default="root")
    parser.add_argument("--password", default="123456")
    parser.add_argument("--out", default="screen.png")
    args = parser.parse_args()

    client = paramiko.SSHClient()
    client.set_missing_host_key_policy(paramiko.AutoAddPolicy())
    client.connect(args.board_ip, username=args.user, password=args.password, timeout=10,
                   allow_agent=False, look_for_keys=False)

    def read_cmd(cmd):
        _, stdout, _ = client.exec_command(cmd, timeout=30)
        return stdout.read()

    size = read_cmd("cat /sys/class/graphics/fb0/virtual_size").decode().strip()
    bpp = int(read_cmd("cat /sys/class/graphics/fb0/bits_per_pixel").decode().strip())
    width, height = [int(x) for x in size.split(",")]

    _, stdout, _ = client.exec_command("cat /dev/fb0", timeout=60)
    data = stdout.read()
    client.close()

    if bpp == 16:
        image = Image.frombytes("RGB", (width, height), data, "raw", "BGR;16")
    elif bpp == 32:
        image = Image.frombytes("RGB", (width, height), data, "raw", "BGRA")
    else:
        raise SystemExit(f"unsupported bpp: {bpp}")

    image.save(args.out)
    colors = image.getcolors(maxcolors=1 << 24)
    print(f"[capture] {width}x{height} bpp={bpp} bytes={len(data)} colors={len(colors) if colors else 'many'}")
    print(f"[capture] saved to {args.out}")


if __name__ == "__main__":
    main()
