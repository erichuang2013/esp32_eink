#!/usr/bin/env python3
"""把 PNG/JPG 轉成黑白紅三色，經序列埠傳給 nanoESP32-C6 顯示在 2.9 吋電子紙。

  python send_image.py 圖片.png
  python send_image.py 圖片.png --full --fit cover
  python send_image.py 圖片.png --preview out.png --no-send

需要：pip install pillow pyserial
板子要先燒錄 eink_receiver 韌體（flash_receiver.bat）。
連接埠不見時會一直等，重新接上後自動傳送。
"""
import argparse
import struct
import sys
import time
import zlib

from PIL import Image, ImageOps

W, H = 296, 128
WHITE, BLACK, RED = 0, 1, 2
PALETTE = [(255, 255, 255), (0, 0, 0), (255, 0, 0)]
RETRY_SECONDS = 1
MAX_FAILURES = 3  # 連得上但傳送失敗時，最多試幾次
PREVIEW = [(226, 227, 220), (38, 38, 40), (176, 42, 38)]


def load(path, rotate, fit):
    im = ImageOps.exif_transpose(Image.open(path)).convert("RGBA")
    base = Image.new("RGBA", im.size, "white")
    im = Image.alpha_composite(base, im).convert("RGB")
    if rotate:
        im = im.rotate(-rotate, expand=True)
    if im.size == (W, H):
        return im
    # 整數倍的圖用 BOX 縮小，像素圖才不會糊掉
    exact = im.width % W == 0 and im.height % H == 0 and im.width // W == im.height // H
    how = Image.Resampling.BOX if exact else Image.Resampling.LANCZOS
    if fit == "stretch" or exact:
        return im.resize((W, H), how)
    if fit == "cover":
        return ImageOps.fit(im, (W, H), how)
    return ImageOps.pad(im, (W, H), how, color="white")


def to_three_colors(im, dither):
    pal = Image.new("P", (1, 1))
    pal.putpalette([v for c in PALETTE for v in c] + list(PALETTE[0]) * 253)
    flat = im.quantize(palette=pal, dither=Image.Dither.NONE)
    if dither == "auto":
        # 有很多像素離三種顏色都很遠，就當成照片處理
        far = sum(
            min(sum((a - b) ** 2 for a, b in zip(px, c)) for c in PALETTE) > 110 ** 2
            for px in pixels(im)
        )
        dither = "on" if far > W * H * 0.15 else "off"
    if dither == "on":
        flat = im.quantize(palette=pal, dither=Image.Dither.FLOYDSTEINBERG)
    codes = [c if c in (BLACK, RED) else WHITE for c in flat.tobytes()]
    return codes, dither


def pixels(im):
    raw = im.tobytes()
    return zip(raw[0::3], raw[1::3], raw[2::3])


def pack(codes, color):
    out = bytearray(W // 8 * H)
    for i, c in enumerate(codes):
        if c == color:
            out[i // 8] |= 0x80 >> (i % 8)  # 296 可被 8 整除，每列剛好對齊
    return bytes(out)


def wait_line(ser, prefixes, timeout):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        line = ser.readline().decode("ascii", "replace").strip()
        if line.startswith("EPD-ERROR"):
            raise RuntimeError(f"板子回報錯誤：{line[10:]}")
        if line == "Busy Timeout!":
            print("板子：面板忙碌逾時，請檢查 BUSY(20) 與 RES(23) 接線")
        if line.startswith(prefixes):
            return line
    return None


class Disconnected(Exception):
    """連接埠不存在、被占用，或傳送途中斷線。"""

    def __init__(self, message, was_open):
        super().__init__(message)
        self.was_open = was_open


def available_ports():
    from serial.tools import list_ports
    return "、".join(sorted(p.device for p in list_ports.comports())) or "沒有"


def send(port, payload, full, wait=True):
    """傳送一張圖。wait=True 時，斷線會等到重新接上，再從頭傳一次。"""
    try:
        import serial  # noqa: F401
    except ImportError:
        raise RuntimeError("缺少 pyserial，請執行：pip install pyserial")
    failures, waiting = 0, False
    while True:
        try:
            return send_once(port, payload, full)
        except Disconnected as e:
            if not wait:
                raise RuntimeError(f"無法使用 {port}（目前可用：{available_ports()}）。"
                                   f"請確認 USB 線，並關閉序列埠監控視窗。\n{e}")
            if e.was_open or not waiting:
                print(f"{port} 斷線或無法開啟（目前可用：{available_ports()}）。"
                      "等待重新連線，接上後會自動傳送，Ctrl+C 取消...")
            waiting, failures = True, 0
            time.sleep(RETRY_SECONDS)
        except RuntimeError as e:
            # 連得上但沒成功，例如板子正在重開機；多試幾次就好
            waiting = False
            failures += 1
            if failures >= MAX_FAILURES:
                raise
            print(f"{e}\n重試（{failures}/{MAX_FAILURES - 1}）...")
            time.sleep(RETRY_SECONDS)


def send_once(port, payload, full):
    import serial
    ser = serial.Serial()
    ser.port, ser.baudrate = port, 115200
    ser.timeout, ser.write_timeout = 0.5, 10
    ser.dtr = ser.rts = False  # 避免開啟連接埠時讓板子重置
    was_open = False
    try:
        ser.open()
        was_open = True
        print(f"已連上 {port}")
        transfer(ser, payload, full)
    except serial.SerialTimeoutException:
        raise RuntimeError(f"資料送不進 {port}，板子沒有在接收。"
                           "如果一直這樣，請重新執行 flash_receiver.bat，再按一下 RESET。")
    except OSError as e:  # SerialException 也是 OSError
        raise Disconnected(str(e), was_open)
    finally:
        try:
            ser.close()
        except OSError:
            pass  # 裝置已經拔掉


def transfer(ser, payload, full):
    for _ in range(10):
        ser.write(b"EPD?")
        if wait_line(ser, "EPD-READY", 1):
            break
    else:
        raise RuntimeError("板子沒有回應。請先執行 flash_receiver.bat 燒錄接收韌體。")
    mode = b"Q" if full else b"F"
    ser.write(b"EPD!" + mode + struct.pack("<I", zlib.crc32(payload)) + payload)
    if not wait_line(ser, "EPD-RECEIVED", 10):
        raise RuntimeError("傳送逾時，板子沒有確認收到圖片。")
    print("圖片已送達，螢幕刷新中...")
    done = wait_line(ser, "EPD-DONE", 60)
    if not done:
        raise RuntimeError("等不到刷新完成的訊息。")
    print(f"完成，刷新花了 {int(done.split()[1]) / 1000:.1f} 秒")


def main():
    for stream in (sys.stdout, sys.stderr):
        stream.reconfigure(errors="replace")
    p = argparse.ArgumentParser(description="傳送圖片到 2.9 吋黑白紅電子紙")
    p.add_argument("image")
    p.add_argument("--port", default="COM3")
    p.add_argument("--full", action="store_true", help="完整刷新（較慢，紅色較飽滿）")
    p.add_argument("--fit", choices=["contain", "cover", "stretch"], default="contain",
                   help="contain 完整顯示留白邊；cover 填滿並裁切；stretch 拉伸")
    p.add_argument("--rotate", type=int, choices=[0, 90, 180, 270], default=0, help="順時針旋轉")
    p.add_argument("--dither", choices=["auto", "on", "off"], default="auto",
                   help="on 適合照片，off 適合文字與圖示")
    p.add_argument("--preview", metavar="PNG", help="另存三色預覽圖")
    p.add_argument("--no-send", action="store_true", help="只轉換，不傳送")
    p.add_argument("--no-wait", action="store_true", help="連不上就直接結束，不等待重新連線")
    a = p.parse_args()
    try:
        codes, dither = to_three_colors(load(a.image, a.rotate, a.fit), a.dither)
        print(f"黑 {codes.count(BLACK)}、紅 {codes.count(RED)}、白 {codes.count(WHITE)} 像素，"
              f"抖色 {'開' if dither == 'on' else '關'}")
        if a.preview:
            im = Image.new("RGB", (W, H))
            im.putdata([PREVIEW[c] for c in codes])
            im.resize((W * 4, H * 4), Image.Resampling.NEAREST).save(a.preview)
        if not a.no_send:
            send(a.port, pack(codes, BLACK) + pack(codes, RED), a.full, not a.no_wait)
    except (OSError, RuntimeError) as e:
        print(f"錯誤：{e}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("\n已取消。")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
