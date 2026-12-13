#!/usr/bin/env python3
"""把本地项目同步到开发虚拟机，可选触发交叉编译。

用法:
    python scripts/sync_to_vm.py
    python scripts/sync_to_vm.py --build
"""
import argparse
import os
import stat
import sys

import paramiko

HOST = "vm.alpha"
USER = "alientek"
PASSWORD = "123456"
REMOTE_ROOT = "/home/alientek/Desktop/alpha_project"

EXCLUDE_DIRS = {".git", "build", ".vscode", ".idea", "__pycache__"}
EXCLUDE_SUFFIXES = (".o", ".so", ".ko", ".pyc")


def iter_files(local_root):
    for dirpath, dirnames, filenames in os.walk(local_root):
        dirnames[:] = [d for d in dirnames if d not in EXCLUDE_DIRS]
        for name in filenames:
            if name.endswith(EXCLUDE_SUFFIXES):
                continue
            path = os.path.join(dirpath, name)
            rel = os.path.relpath(path, local_root).replace(os.sep, "/")
            yield path, rel


def ensure_remote_dir(sftp, path):
    parts = path.strip("/").split("/")
    current = ""
    for part in parts:
        current += "/" + part
        try:
            sftp.stat(current)
        except IOError:
            sftp.mkdir(current)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--build", action="store_true", help="同步后执行远程交叉编译")
    args = parser.parse_args()

    local_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

    client = paramiko.SSHClient()
    client.set_missing_host_key_policy(paramiko.AutoAddPolicy())
    client.connect(HOST, username=USER, password=PASSWORD, timeout=10)
    sftp = client.open_sftp()

    uploaded = 0
    for local_path, rel in iter_files(local_root):
        remote_path = REMOTE_ROOT + "/" + rel
        ensure_remote_dir(sftp, os.path.dirname(remote_path))
        should_upload = True
        try:
            remote_stat = sftp.stat(remote_path)
            local_stat = os.stat(local_path)
            if remote_stat.st_size == local_stat.st_size and int(remote_stat.st_mtime) >= int(local_stat.st_mtime):
                should_upload = False
        except IOError:
            pass
        if should_upload:
            sftp.put(local_path, remote_path)
            uploaded += 1
            if local_path.endswith(".sh") or local_path.endswith(".py"):
                sftp.chmod(remote_path, stat.S_IRWXU | stat.S_IRGRP | stat.S_IXGRP | stat.S_IROTH | stat.S_IXOTH)

    print(f"[sync] uploaded {uploaded} file(s) -> {REMOTE_ROOT}")
    sftp.close()

    if args.build:
        cmd = f"cd {REMOTE_ROOT} && bash scripts/build.sh"
        _, stdout, stderr = client.exec_command(cmd, timeout=1200)
        out = stdout.read().decode(errors="replace")
        err = stderr.read().decode(errors="replace")
        print(out)
        if err:
            print("--- stderr ---")
            print(err)
        code = stdout.channel.recv_exit_status()
        print(f"[build] exit code {code}")
        if code != 0:
            sys.exit(code)

    client.close()


if __name__ == "__main__":
    main()
