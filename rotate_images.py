#!/usr/bin/env python3
"""輪流把資料夾裡的圖片傳到電子紙，按 Ctrl+C 停止。

  python rotate_images.py                  pics 資料夾，每 10 分鐘換一張
  python rotate_images.py --minutes 30 --full
  python rotate_images.py --shuffle --port COM5

USB 斷線時會等到重新接上，再把該張圖傳出去。
依檔名順序播放。執行中可以隨時增減資料夾裡的圖片。
"""
import argparse
import random
import sys
import time
from datetime import datetime, timedelta
from pathlib import Path

import send_image as si

MIN_MINUTES = 3  # 三色電子紙不適合更頻繁地刷新
TYPES = {".png", ".jpg", ".jpeg", ".bmp"}


def find_images(folder):
    return sorted(p for p in Path(folder).iterdir() if p.suffix.lower() in TYPES)


def next_image(images, last, shuffle):
    if shuffle:
        return random.choice([p for p in images if p != last] or images)
    later = [p for p in images if last is not None and p > last]
    return later[0] if later else images[0]


def main():
    for stream in (sys.stdout, sys.stderr):
        stream.reconfigure(errors="replace")
    p = argparse.ArgumentParser(description="輪播圖片到 2.9 吋黑白紅電子紙")
    p.add_argument("folder", nargs="?", default=str(Path(__file__).resolve().parent / "pics"))
    p.add_argument("--minutes", type=float, default=10, help=f"每張停留幾分鐘，最少 {MIN_MINUTES}")
    p.add_argument("--port", default="COM3")
    p.add_argument("--full", action="store_true", help="完整刷新（預設為快刷）")
    p.add_argument("--shuffle", action="store_true", help="隨機順序")
    p.add_argument("--fit", choices=["contain", "cover", "stretch"], default="contain")
    p.add_argument("--dither", choices=["auto", "on", "off"], default="auto")
    a = p.parse_args()
    if a.minutes < MIN_MINUTES:
        print(f"間隔太短會讓面板老化較快，改為 {MIN_MINUTES} 分鐘。")
        a.minutes = MIN_MINUTES

    last, shown = None, None
    try:
        while True:
            try:
                images = find_images(a.folder)
                if not images:
                    raise RuntimeError(f"{a.folder} 裡沒有圖片")
                last = next_image(images, last, a.shuffle)
                print(f"[{datetime.now():%H:%M}] {last.name}")
                codes, _ = si.to_three_colors(si.load(last, 0, a.fit), a.dither)
                payload = si.pack(codes, si.BLACK) + si.pack(codes, si.RED)
                if payload == shown:
                    print("和目前畫面相同，不刷新")
                else:
                    si.send(a.port, payload, a.full)
                    shown = payload
            except (OSError, RuntimeError) as e:
                print(f"錯誤：{e}")  # 下一輪再試
            print(f"下一張：{datetime.now() + timedelta(minutes=a.minutes):%H:%M}（Ctrl+C 停止）")
            time.sleep(a.minutes * 60)
    except KeyboardInterrupt:
        print("\n已停止，螢幕會保留最後一張圖。")


if __name__ == "__main__":
    main()
