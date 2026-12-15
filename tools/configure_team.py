#!/usr/bin/env python3
"""Nhập cấu hình cục bộ cho hai board; không gửi dữ liệu lên bất kỳ máy chủ nào.

Chạy ở máy chuẩn bị source: python3 tools/configure_team.py
Kiểm tra đã điền đủ chưa: python3 tools/configure_team.py --check
Dùng được với Python 3.8+; chỉ dùng thư viện chuẩn, không cần pip.
"""
import argparse
import getpass
import json
import os
from pathlib import Path
import re
import tempfile

ROOT = Path(__file__).resolve().parents[1]
PATH_A = ROOT / "Board_A_PlatformIO/include/board_a_secrets.h"
PATH_B = ROOT / "Board_B_PlatformIO/include/board_b_secrets.h"
PLACEHOLDERS = {"YOUR_WIFI_SSID", "YOUR_WIFI_PASSWORD", "TOKEN_DEVICE_A", "TOKEN_DEVICE_B", ""}


def read_existing(path):
    """Đọc đúng ba string C++ do tool tạo; không chạy hay eval nội dung file."""
    values = {}
    if not path.exists():
        return values
    content = path.read_text(encoding="utf-8")
    for name in ("WIFI_NAME", "WIFI_PASSWORD", "COREIOT_TOKEN"):
        found = re.search(r'\b' + name + r'\s*=\s*("(?:\\.|[^"\\])*")\s*;', content)
        if found:
            try:
                values[name] = json.loads(found.group(1))
            except ValueError:
                pass
    return values


def read_peer(path, macro):
    """Lấy lại MAC đã điền trong lần chạy trước, để không bắt nhóm nhập lại."""
    if not path.exists():
        return ""
    text = path.read_text(encoding="utf-8")
    found = re.search(r'#define\s+' + re.escape(macro) + r'\s+\{([^}]+)\}', text)
    if not found:
        return ""
    try:
        values = [int(word.strip(), 0) for word in found.group(1).split(",")]
        if len(values) != 6 or any(x < 0 or x > 255 for x in values) or not any(values):
            return ""
        return ":".join("{:02X}".format(x) for x in values)
    except ValueError:
        return ""


def parse_mac(text):
    """MAC phải là Station MAC unicast, không dùng MAC router/broadcast."""
    compact = text.strip().replace(":", "").replace("-", "")
    if not re.fullmatch(r"[0-9a-fA-F]{12}", compact):
        raise ValueError("MAC cần đủ 6 byte, ví dụ AA:BB:CC:DD:EE:FF.")
    data = bytes.fromhex(compact)
    if not any(data) or data[0] & 1:
        raise ValueError("Cần MAC unicast thật, không dùng toàn 0 hoặc multicast.")
    return list(data)


def ask(label, old="", hidden=False, required=False, trim=True):
    """Enter giữ giá trị cũ; token/mật khẩu không được in ra màn hình."""
    saved = old if old not in PLACEHOLDERS else ""
    suffix = " [Enter giữ giá trị đã có]" if saved else ""
    while True:
        raw = (getpass.getpass if hidden else input)(label + suffix + ": ")
        value = raw.strip() if trim else raw
        value = value or saved
        if value or not required:
            return value
        print("Mục này cần có giá trị để kết nối.")


def ask_mac(label, old=""):
    """Có thể bỏ qua MAC ở lượt đầu, khi nhóm mới nạp để lấy log Station MAC."""
    while True:
        value = ask(label + " (chưa có thì Enter bỏ qua)", old)
        if not value:
            return [0] * 6
        try:
            return parse_mac(value)
        except ValueError as error:
            print(error)


def write_private(path, values, macro, peer, fan_pins=None):
    """Ghi atomically để không để lại file cấu hình nửa chừng; đặt quyền 600."""
    lines = [
        "#pragma once",
        "// Cấu hình riêng do nhóm nhập. Không commit file này lên Git công khai.",
    ]
    for name in ("WIFI_NAME", "WIFI_PASSWORD", "COREIOT_TOKEN"):
        lines.append("constexpr const char* {} = {};".format(
            name, json.dumps(values[name], ensure_ascii=False)))
    lines.append("// MAC của BOARD CÒN LẠI, không phải MAC của chính board này.")
    lines.append("#define {} {{{}}}".format(macro, ", ".join("0x{:02X}".format(x) for x in peer)))
    if fan_pins:
        lines.extend([
            "#ifndef BOARD_B_FAN_S1",
            "#define BOARD_B_FAN_S1 {}".format(fan_pins[0]),
            "#endif",
            "#ifndef BOARD_B_FAN_S2",
            "#define BOARD_B_FAN_S2 {}".format(fan_pins[1]),
            "#endif",
        ])
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile("w", encoding="utf-8", dir=str(path.parent),
                                     prefix=".team-config-", delete=False) as dest:
        dest.write("\n".join(lines) + "\n")
        temp_name = dest.name
    try:
        os.chmod(temp_name, 0o600)
        os.replace(temp_name, str(path))
    finally:
        if os.path.exists(temp_name):
            os.unlink(temp_name)


def check():
    """Chỉ báo có/thiếu cấu hình. Không kiểm tra mạng và không in giá trị bí mật."""
    ready = True
    for label, path, macro in (
            ("A", PATH_A, "BOARD_A_PEER_MAC"), ("B", PATH_B, "BOARD_B_PEER_MAC")):
        values = read_existing(path)
        missing = [name for name in ("WIFI_NAME", "COREIOT_TOKEN")
                   if values.get(name, "") in PLACEHOLDERS]
        ready = ready and not missing
        print("Board {}: {}".format(label, "đã có Wi-Fi/token" if not missing
                                   else "thiếu " + ", ".join(missing)))
        print("  ESP-NOW: " + ("đã có MAC peer" if read_peer(path, macro) else "chưa điền MAC peer"))
    print("Đây là kiểm tra file, không chứng minh board/server đã kết nối.")
    return ready


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--fan-s1", type=int, default=10, help="GPIO S1 của quạt; mặc định D7/GPIO10")
    parser.add_argument("--fan-s2", type=int, default=17, help="GPIO S2 của quạt; mặc định D8/GPIO17")
    args = parser.parse_args()
    if args.check:
        raise SystemExit(0 if check() else 1)
    # GPIO chi tiết được firmware kiểm tra thêm; tool chặn số vô lý và chân trùng.
    if not (0 <= args.fan_s1 <= 48 and 0 <= args.fan_s2 <= 48) or args.fan_s1 == args.fan_s2:
        parser.error("Hai GPIO phải khác nhau, nằm trong khoảng 0..48 và đúng pinout thực tế.")
    old_a, old_b = read_existing(PATH_A), read_existing(PATH_B)
    print("Nhập cấu hình cho hai YoloUNO. Token không phải mật khẩu tài khoản CoreIOT.")
    print("Các file secrets hiện có sẽ được cập nhật; Enter giữ giá trị cũ.")
    ssid = ask("Tên Wi-Fi 2.4 GHz dùng tại nơi nạp", old_a.get("WIFI_NAME", ""), required=True)
    password = ask("Mật khẩu Wi-Fi (có thể để trống nếu mạng mở)",
                   old_a.get("WIFI_PASSWORD", ""), hidden=True, trim=False)
    token_a = ask("Access token Room Sensor A", old_a.get("COREIOT_TOKEN", ""),
                  hidden=True, required=True)
    token_b = ask("Access token Fan Control B", old_b.get("COREIOT_TOKEN", ""),
                  hidden=True, required=True)
    if token_a == token_b:
        parser.error("Hai Device phải dùng hai token khác nhau. Chưa ghi file nào.")
    mac_a = ask_mac("Station MAC của A", read_peer(PATH_B, "BOARD_B_PEER_MAC"))
    mac_b = ask_mac("Station MAC của B", read_peer(PATH_A, "BOARD_A_PEER_MAC"))
    write_private(PATH_A, {"WIFI_NAME": ssid, "WIFI_PASSWORD": password,
                           "COREIOT_TOKEN": token_a}, "BOARD_A_PEER_MAC", mac_b)
    write_private(PATH_B, {"WIFI_NAME": ssid, "WIFI_PASSWORD": password,
                           "COREIOT_TOKEN": token_b}, "BOARD_B_PEER_MAC", mac_a,
                  (args.fan_s1, args.fan_s2))
    print("Đã ghi hai file cấu hình. Không có token/mật khẩu nào được in ra.")
    check()


if __name__ == "__main__":
    try:
        main()
    except (EOFError, KeyboardInterrupt):
        print("\nĐã dừng nhập cấu hình.")
        raise SystemExit(1)
