import importlib.util
from pathlib import Path
import struct
import tempfile
import unittest
import zlib

spec = importlib.util.spec_from_file_location('capture_screen', Path(__file__).parents[1] / 'tools/capture_screen.py')
capture = importlib.util.module_from_spec(spec)
spec.loader.exec_module(capture)

class CaptureTest(unittest.TestCase):
    def test_real_rgb565_and_png(self):
        lines = ['ordinary device log', 'TEA_SCREEN_BEGIN 2 2',
                 'TEA_SCREEN_STATE phase=brew yaw=0.3',
                 'TEA_SCREEN_DATA 0001F800000107E00001001F0001FFFF', 'TEA_SCREEN_END 4']
        width, height, rgb, state = capture.decode_frame(lines)
        self.assertEqual(rgb, bytes([255, 0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255]))
        self.assertEqual(state['phase'], 'brew')
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'frame.png'
            capture.write_png(path, width, height, rgb)
            data = path.read_bytes()
            self.assertEqual(data[:8], b'\x89PNG\r\n\x1a\n')
            offset = 8
            while offset < len(data):
                length = struct.unpack('>I', data[offset:offset + 4])[0]
                kind = data[offset + 4:offset + 8]
                payload = data[offset + 8:offset + 8 + length]
                if kind == b'IDAT':
                    self.assertEqual(zlib.decompress(payload), b'\0' + rgb[:6] + b'\0' + rgb[6:])
                offset += length + 12

    def test_reject_incomplete_frame(self):
        with self.assertRaises(ValueError):
            capture.decode_frame(['TEA_SCREEN_BEGIN 2 2', 'TEA_SCREEN_DATA 00010000', 'TEA_SCREEN_END 4'])

    def test_reject_overrun(self):
        with self.assertRaises(ValueError):
            capture.decode_frame(['TEA_SCREEN_BEGIN 2 2', 'TEA_SCREEN_DATA FFFF0000'])

if __name__ == '__main__':
    unittest.main()
