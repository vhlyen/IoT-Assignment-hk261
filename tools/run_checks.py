#!/usr/bin/env python3
"""Chạy lại kiểm tra mà không cần kit.

python3 tools/run_checks.py             -> test logic và JavaScript nếu có Node
python3 tools/run_checks.py --build     -> thêm build tất cả environment A/B
Cần g++ hoặc clang++; PlatformIO chỉ cần khi dùng --build.
Không upload firmware và không kết nối server.
"""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def run(command, cwd=None):
    """Không dùng shell=True; đường dẫn có khoảng trắng vẫn truyền đúng."""
    print("+ " + " ".join(str(x) for x in command), flush=True)
    subprocess.run([str(x) for x in command], cwd=str(cwd or ROOT), check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", action="store_true")
    args = parser.parse_args()
    compiler = shutil.which("g++") or shutil.which("clang++")
    if not compiler:
        parser.error("Cần C++ compiler; macOS cài Command Line Tools hoặc chỉ bấm Build trong VS Code.")
    # Chỉ ghi executable test vào thư mục tạm, không đưa vào code nạp lên board.
    with tempfile.TemporaryDirectory(prefix="iot-native-check-") as temp:
        for board, test in (("Board_A_PlatformIO", "check_contract.cpp"),
                            ("Board_B_PlatformIO", "check_logic.cpp")):
            dest = Path(temp) / board
            run([compiler, "-std=c++11", "-Wall", "-Wextra", "-Werror",
                 "-I" + str(ROOT / board / "include"),
                 ROOT / board / "tools" / test, "-o", dest])
            run([dest])
    node = shutil.which("node")
    if node:
        run([node, ROOT / "tools/check_coreiot.js"])
    else:
        print("SKIP: chưa có Node.js; chưa chạy lại Script Filter. Không ảnh hưởng build firmware.")
    if args.build:
        pio = shutil.which("pio") or shutil.which("platformio")
        if not pio:
            for candidate in (Path.home() / ".platformio/penv/bin/pio",
                              Path.home() / ".platformio/penv/Scripts/platformio.exe"):
                if candidate.exists():
                    pio = str(candidate)
                    break
        if not pio:
            parser.error("Chưa tìm thấy PlatformIO CLI; dùng Terminal PlatformIO trong VS Code.")
        for board, environments in (
            ("Board_A_PlatformIO", ("yolo_uno", "yolo_uno_test", "yolo_uno_sequence", "yolo_uno_modbus")),
            ("Board_B_PlatformIO", ("yolo_uno", "yolo_uno_fan_test", "yolo_uno_led_test", "yolo_uno_ota_v110"))):
            command = [pio, "run", "-d", ROOT / board]
            for env in environments:
                command.extend(["-e", env])
            run(command)
    print("Các lệnh đã chọn đều thành công. Chưa có phép thử nào ở đây xác nhận phần cứng/server.")


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        print("FAIL: một kiểm tra/build thất bại; xem log ngay phía trên.", file=sys.stderr)
        raise SystemExit(error.returncode or 1)
