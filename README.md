# esp32_eink

用 nanoESP32-C6 驅動 2.9 吋黑白紅電子紙（296 × 128，面板 ZJYE290S08ROG01），並從電腦傳 PNG 過去顯示。

![格言畫面](motto_preview.png)

## 接線

| 電子紙 | nanoESP32-C6 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SCL | GPIO21 |
| SDA | GPIO19 |
| RES | GPIO23 |
| DC | GPIO22 |
| CS | GPIO18 |
| BUSY | GPIO20 |

## 傳圖片到螢幕

需要 Windows 與 Python 3。USB 線接哪個 Type-C 埠都可以（CH343 或 ESP32-C6 原生 USB），但不要同時接到兩台電腦或電源。

1. 執行一次 `flash_receiver.bat`，燒錄接收韌體。
2. 按一下板子的 RESET，等兩三秒。
3. 把 PNG 或 JPG 拖到 `send_image.bat` 上。

連接埠預設是 COM3。要改的話：`flash_receiver.bat COM5`、`send_image.bat pic.png --port COM5`。

也可以直接用 Python：

```
pip install pillow pyserial
python send_image.py pic.png --port COM3
```

| 選項 | 作用 |
|---|---|
| `--full` | 完整刷新，較慢，紅色較飽滿（預設為快刷） |
| `--fit contain\|cover\|stretch` | 留白邊、填滿裁切、拉伸 |
| `--rotate 90` | 順時針旋轉 |
| `--dither auto\|on\|off` | 照片用 on，文字和圖示用 off |
| `--preview out.png --no-send` | 只轉換並存預覽圖 |
| `--no-wait` | 連不上就直接結束 |

連接埠不見時會一直等，重新接上後自動把整張圖重傳一次。

圖片只放在板子的 RAM，不寫入 flash。傳輸協定寫在 `eink_receiver/eink_receiver.ino` 開頭。

## 輪播

雙擊 `rotate_images.bat`，會依檔名順序輪流顯示 `pics/` 裡的圖片，預設每 10 分鐘換一張，按 Ctrl+C 停止。執行中可以隨時增減圖片。

```
rotate_images.bat --minutes 30 --full
rotate_images.bat --shuffle --port COM5
```

間隔最短 3 分鐘，避免三色面板老化過快。

| 無住生心 | 面對它、接受它、處理它、放下它 |
|---|---|
| ![無住生心](pics/1_wuzhu.png) | ![面對它、接受它、處理它、放下它](pics/2_fangxia.png) |

## 內容

| 程式 | 燒錄 | 說明 |
|---|---|---|
| `eink_receiver/` | `flash_receiver.bat` | 接收電腦傳來的圖片 |
| `eink_motto/` | `flash_motto.bat` | 固定顯示格言；短按 BOOT 快刷，長按完整刷新 |
| `eink_red_test/` | `flash_red_test.bat` | 三色測試圖 |
| `eink_hello/` | `flash_eink.bat` | Hello World |

除了 `eink_receiver`，其他程式的序列埠訊息只從 CH343 埠送出。

`eink_emulator.html` 是瀏覽器版的螢幕模擬器。

## 自行編譯

Arduino ESP32 core 3.x 以上，開發板選 ESP32C6 Dev Module，USB CDC On Boot 選 Disabled。`eink_hello` 和 `eink_red_test` 另外需要 GxEPD2 與 Adafruit GFX Library。
