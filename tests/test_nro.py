import importlib.util
import pathlib
import struct
import unittest
spec = importlib.util.spec_from_file_location("verify_nro", pathlib.Path(__file__).resolve().parents[1] / "scripts/verify-nro.py")
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)
class VerifyNro(unittest.TestCase):
    def sample(self):
        data = bytearray(0x300)
        data[0x10:0x14] = b"NRO0"
        struct.pack_into("<I", data, 0x18, 0x300)
        for i in range(3):
            struct.pack_into("<II", data, 0x20 + i * 8, i * 0x100, 0x100)
        return data
    def test_valid(self):
        self.assertEqual(mod.verify(self.sample()), 0x300)
    def test_truncated(self):
        with self.assertRaises(ValueError):
            mod.verify(self.sample()[:-1])
    def test_bad_magic(self):
        with self.assertRaises(ValueError):
            mod.verify(bytes(0x300))
    def test_overlap(self):
        data = self.sample()
        struct.pack_into("<I", data, 0x28, 0x80)
        with self.assertRaises(ValueError):
            mod.verify(data)
    def test_empty_text(self):
        data = self.sample()
        struct.pack_into("<II", data, 0x20, 0, 0)
        with self.assertRaises(ValueError):
            mod.verify(data)
    def test_shifted_text(self):
        data = self.sample()
        struct.pack_into("<II", data, 0x20, 0x80, 0x80)
        with self.assertRaises(ValueError):
            mod.verify(data)
    def test_appended_assets(self):
        self.assertEqual(mod.verify(self.sample() + b"ASET"), 0x300)
if __name__ == "__main__":
    unittest.main()
