#!/usr/bin/env python3
"""Export the device's real RGB565 Canvas to PNG over its existing USB serial port."""
import argparse
import datetime
import json
from pathlib import Path
import struct
import time
import zlib


def decode_frame(lines):
    width = height = 0
    rgb = bytearray()
    state = {}
    for raw in lines:
        text = raw.decode('ascii', errors='replace') if isinstance(raw, bytes) else raw
        start = text.find('TEA_SCREEN_')
        if start < 0:
            continue
        text = text[start:].strip()
        if text.startswith('TEA_SCREEN_ERROR '):
            raise RuntimeError('设备截图失败：' + text.split(' ', 1)[1])
        if text.startswith('TEA_SCREEN_BEGIN '):
            _, w, h = text.split()
            width, height = int(w), int(h)
            if not (1 <= width <= 800 and 1 <= height <= 800):
                raise ValueError('截图尺寸无效')
            rgb.clear()
            state = {}
        elif width and text.startswith('TEA_SCREEN_STATE '):
            state = dict(item.split('=', 1) for item in text.split()[1:])
        elif width and text.startswith('TEA_SCREEN_DATA '):
            payload = text.split(' ', 1)[1]
            if len(payload) % 8:
                raise ValueError('截图数据行不完整')
            for i in range(0, len(payload), 8):
                count = int(payload[i:i + 4], 16)
                color = int(payload[i + 4:i + 8], 16)
                if count == 0 or len(rgb) + count * 3 > width * height * 3:
                    raise ValueError('截图像素数量无效')
                pixel = bytes((((color >> 11) & 31) * 255 // 31,
                               ((color >> 5) & 63) * 255 // 63,
                               (color & 31) * 255 // 31))
                rgb.extend(pixel * count)
        elif width and text.startswith('TEA_SCREEN_END '):
            if int(text.split()[1]) != width * height or len(rgb) != width * height * 3:
                raise ValueError('截图未完整接收，请重新截取')
            return width, height, bytes(rgb), state
    raise RuntimeError('未收到完整截图；请确认设备已运行支持截图的新固件')


def write_png(path, width, height, rgb):
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff)
    rows = b''.join(b'\0' + rgb[y * width * 3:(y + 1) * width * 3] for y in range(height))
    header = struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0)
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))


def open_port(name):
    import serial
    port = serial.Serial(port=None, baudrate=115200, timeout=.25, exclusive=True)
    # Both asserted is the neutral state of this board's two-transistor reset circuit.
    # Release RTS before DTR to avoid pulsing EN when opening the port.
    port.dtr = True
    port.rts = True
    port.port = name
    port.open()
    port.rts = False
    port.dtr = False
    import termios
    settings = termios.tcgetattr(port.fileno())
    settings[2] &= ~termios.HUPCL
    termios.tcsetattr(port.fileno(), termios.TCSANOW, settings)
    return port


def choose_port(name):
    if name:
        return name
    from serial.tools import list_ports
    matches = [p.device for p in list_ports.comports() if p.vid == 0x1a86 and p.pid == 0x55d3]
    if len(matches) != 1:
        raise RuntimeError('请连接开发板的数据 USB 口；有多个设备时用 --port 指定串口')
    return matches[0]


def capture(port, output):
    def lines():
        until = time.monotonic() + 60
        while time.monotonic() < until:
            raw = port.readline()
            if raw:
                yield raw
    port.reset_input_buffer()
    port.write(b'shot\n')
    width, height, rgb, state = decode_frame(lines())
    output.parent.mkdir(parents=True, exist_ok=True)
    write_png(output, width, height, rgb)
    output.with_suffix('.json').write_text(json.dumps(state, ensure_ascii=False, indent=2) + '\n')
    print('已保存设备截图：' + str(output.resolve()), flush=True)
    return output


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port')
    parser.add_argument('--output', type=Path)
    parser.add_argument('--interactive', action='store_true')
    args = parser.parse_args()
    port = open_port(choose_port(args.port))
    print('已连接。截图读取设备当前画面，不重新渲染、不重新烧录。', flush=True)
    try:
        while True:
            if args.interactive:
                answer = input('先在屏幕上调整好视角，再按回车截图；输入 q 后回车退出：')
                if answer.strip().lower() == 'q':
                    break
            timestamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
            output = args.output or Path(__file__).resolve().parents[1] / 'captures' / ('tea-' + timestamp + '.png')
            capture(port, output)
            if not args.interactive:
                break
    finally:
        port.close()


if __name__ == '__main__':
    try:
        main()
    except (RuntimeError, ValueError, OSError) as error:
        raise SystemExit('截图失败：' + str(error))
