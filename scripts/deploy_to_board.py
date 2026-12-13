#!/usr/bin/env python3
"""从虚拟机取回编译好的程序并部署到开发板。

用法:
    python scripts/deploy_to_board.py --board-ip 192.168.0.123
    python scripts/deploy_to_board.py --board-ip 192.168.0.123 --run
"""
import argparse
import os
import sys
import tempfile

import paramiko
from cryptography.hazmat.primitives import hashes

# 出厂系统是 dropbear 2015，只支持 ssh-rsa / group14-sha1，新版 paramiko 默认禁用
paramiko.Transport._preferred_keys = ("ssh-rsa",) + tuple(
    k for k in paramiko.Transport._preferred_keys if k != "ssh-rsa")
paramiko.Transport._preferred_kex = tuple(paramiko.Transport._preferred_kex) + (
    "diffie-hellman-group14-sha1",
    "diffie-hellman-group-exchange-sha1",
    "diffie-hellman-group1-sha1",
)
paramiko.Transport._key_info["ssh-rsa"] = paramiko.RSAKey
paramiko.RSAKey.HASHES["ssh-rsa"] = hashes.SHA1

VM_HOST = "vm.alpha"
VM_USER = "alientek"
VM_PASSWORD = "123456"
VM_BIN = "/home/alientek/Desktop/alpha_project/app/build/alpha_terminal"
VM_UAC_KO = "/home/alientek/Desktop/alpha_project/driver/uac1/usb_f_uac1.ko"
VM_HID_KO = "/home/alientek/Desktop/alpha_project/driver/hid/usb_f_hid.ko"

BOARD_APP_DIR = "/root/alpha_terminal"


def connect(host, user, password):
    client = paramiko.SSHClient()
    client.set_missing_host_key_policy(paramiko.AutoAddPolicy())
    client.connect(host, username=user, password=password, timeout=10,
                   allow_agent=False, look_for_keys=False)
    return client


def run(client, command, timeout=30):
    _, stdout, stderr = client.exec_command(command, timeout=timeout)
    code = stdout.channel.recv_exit_status()
    return code, stdout.read().decode(errors="replace"), stderr.read().decode(errors="replace")


def put_bytes(client, data, remote_path):
    stdin, stdout, stderr = client.exec_command(f"cat > {remote_path}")
    stdin.write(data)
    stdin.flush()
    stdin.channel.shutdown_write()
    code = stdout.channel.recv_exit_status()
    if code != 0:
        raise RuntimeError(f"upload {remote_path} failed: {stderr.read().decode(errors='replace')}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--board-ip", required=True, help="开发板 IP")
    parser.add_argument("--user", default="root")
    parser.add_argument("--password", default="123456")
    parser.add_argument("--run", action="store_true", help="部署后重启应用")
    args = parser.parse_args()

    project_dir = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

    # 1. 从虚拟机取二进制和内核模块
    vm = connect(VM_HOST, VM_USER, VM_PASSWORD)
    uac_bytes = b""
    hid_bytes = b""
    with tempfile.TemporaryDirectory() as tmp:
        local_bin = os.path.join(tmp, "alpha_terminal")
        sftp = vm.open_sftp()
        sftp.get(VM_BIN, local_bin)
        try:
            local_uac = os.path.join(tmp, "usb_f_uac1.ko")
            sftp.get(VM_UAC_KO, local_uac)
            with open(local_uac, "rb") as f:
                uac_bytes = f.read()
        except IOError:
            print("[deploy] warning: usb_f_uac1.ko not found on VM")
        try:
            local_hid = os.path.join(tmp, "usb_f_hid.ko")
            sftp.get(VM_HID_KO, local_hid)
            with open(local_hid, "rb") as f:
                hid_bytes = f.read()
        except IOError:
            print("[deploy] warning: usb_f_hid.ko not found on VM")
        sftp.close()
        vm.close()
        with open(local_bin, "rb") as f:
            binary = f.read()

    with open(os.path.join(project_dir, "scripts", "run_on_board.sh"), "rb") as f:
        runner = f.read()
    with open(os.path.join(project_dir, "scripts", "usb_audio.sh"), "rb") as f:
        usb_script = f.read()

    # 2. 部署到开发板
    board = connect(args.board_ip, args.user, args.password)
    code, out, err = run(board, f"mkdir -p {BOARD_APP_DIR}")
    if code != 0:
        print(err)
        sys.exit(code)

    # 先停掉正在运行的程序，卸载旧的 icm20608 模块（改用软件 SPI 后不再需要）
    run(board, "pkill alpha_terminal 2>/dev/null; sleep 1; /sbin/rmmod icm20608 2>/dev/null; sleep 1")

    put_bytes(board, binary, f"{BOARD_APP_DIR}/alpha_terminal")
    if uac_bytes:
        put_bytes(board, uac_bytes, f"{BOARD_APP_DIR}/usb_f_uac1.ko")
    if hid_bytes:
        put_bytes(board, hid_bytes, f"{BOARD_APP_DIR}/usb_f_hid.ko")
    put_bytes(board, runner, f"{BOARD_APP_DIR}/run_on_board.sh")
    put_bytes(board, usb_script, f"{BOARD_APP_DIR}/usb_audio.sh")
    run(board, "rm -f /root/alpha_terminal/usb_f_uac2.ko")
    code, out, err = run(board, f"chmod +x {BOARD_APP_DIR}/alpha_terminal {BOARD_APP_DIR}/run_on_board.sh {BOARD_APP_DIR}/usb_audio.sh")
    if code != 0:
        print(err)
        sys.exit(code)

    code, out, err = run(board, f"wc -c < {BOARD_APP_DIR}/alpha_terminal")
    print(f"[deploy] remote size: {out.strip()} bytes (local {len(binary)})")
    if out.strip() != str(len(binary)):
        print("[deploy] size mismatch, abort")
        sys.exit(1)

    if uac_bytes:
        code, out, err = run(board, f"wc -c < {BOARD_APP_DIR}/usb_f_uac1.ko")
        print(f"[deploy] uac module size: {out.strip()} bytes (local {len(uac_bytes)})")
        if out.strip() != str(len(uac_bytes)):
            print("[deploy] uac size mismatch, abort")
            sys.exit(1)

    if hid_bytes:
        code, out, err = run(board, f"wc -c < {BOARD_APP_DIR}/usb_f_hid.ko")
        print(f"[deploy] hid module size: {out.strip()} bytes (local {len(hid_bytes)})")
        if out.strip() != str(len(hid_bytes)):
            print("[deploy] hid size mismatch, abort")
            sys.exit(1)

    # 上传音频资源
    sound_dir = os.path.join(project_dir, "app", "assets", "sounds")
    run(board, f"mkdir -p {BOARD_APP_DIR}/assets/sounds")
    sound_count = 0
    if os.path.isdir(sound_dir):
        for name in sorted(os.listdir(sound_dir)):
            if not name.endswith(".wav"):
                continue
            with open(os.path.join(sound_dir, name), "rb") as f:
                put_bytes(board, f.read(), f"{BOARD_APP_DIR}/assets/sounds/{name}")
            sound_count += 1
    print(f"[deploy] uploaded {sound_count} sound file(s)")

    print(f"[deploy] uploaded {len(binary)} bytes -> {args.board_ip}:{BOARD_APP_DIR}")

    if args.run:
        run(board, "pkill alpha_terminal 2>/dev/null; sleep 1")
        run(board, f"cd {BOARD_APP_DIR} && nohup ./run_on_board.sh "
                   f"> /tmp/alpha_terminal.log 2>&1 & echo started")
        print("[deploy] app started, log: /tmp/alpha_terminal.log")

    board.close()


if __name__ == "__main__":
    main()
