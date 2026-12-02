"""Check the shipped Dystopian atlases against their reproducible sources."""

import hashlib
import json
from pathlib import Path
import re
import sys
import unittest
import zlib

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from dystopian_models import MODELS
from generate_dystopian_art import ALIGNMENT, LANDMARKS, MEDIUM_LANDMARKS, POOLS, bake, packed_levels


ROOT = Path(__file__).resolve().parents[2]
PLATFORM = ROOT / "duct-tape-doom-main/platform"


class ArchitectureAtlas(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.manifest = json.loads((ROOT / "docs/assets/dystopian/atlas.json").read_text())
        header = (PLATFORM / "scene3d/dystopian_art.generated.h").read_text()
        cls.size = tuple(cls.manifest["size"])
        cls.levels = cls.manifest["levels"]
        cls.rects = [asset["rect"] for asset in cls.manifest["assets"]]
        cls.payloads = []
        for name in ("color", "emission"):
            packed = re.search(rf"{name}\[\]=\{{([^}}]+)", header)[1]
            data = zlib.decompress(bytes.fromhex("".join(re.findall(r"0x([0-9a-f]{2})", packed))))
            assert len(data) == cls.manifest["payload_bytes_per_atlas"]
            assert hashlib.sha256(data).hexdigest() == cls.manifest[f"{name}_sha256"]
            cls.payloads.append(data)

    def test_metadata_and_reproduction(self):
        width, height = self.size
        self.assertLessEqual(max(self.size), 2048)
        self.assertEqual(ALIGNMENT, 1 << (self.levels-1))
        self.assertGreaterEqual(len(self.rects), 16)
        sprites = [bake(model) for model in MODELS]
        for model, sprite, asset in zip(MODELS, sprites, self.manifest["assets"], strict=True):
            x, y, w, h = asset["rect"]
            self.assertEqual(asset["id"], model.build.__name__)
            self.assertEqual((h, w), sprite[0].shape[:2])
            self.assertAlmostEqual(asset["aspect"], w/h)
            self.assertAlmostEqual(asset["ground"], sprite[2])
            self.assertTrue(0 < asset["ground"] < 1)
            self.assertEqual((x % ALIGNMENT, y % ALIGNMENT), (0, 0))
            self.assertTrue(ALIGNMENT <= x < x+w <= width-ALIGNMENT)
            self.assertTrue(ALIGNMENT <= y < y+h <= height-ALIGNMENT)
        for channel, data in enumerate(self.payloads):
            self.assertEqual(data, b"".join(packed_levels(sprites, self.rects, self.size, channel)))
        glsl = (PLATFORM / "shaders/dystopian_art.generated.glsl").read_text()
        for rect in self.rects:
            self.assertIn("vec4("+",".join(f"{v:.6f}" for v in rect)+")", glsl)

    def test_mip_isolation_and_registered_masks(self):
        width, height = self.size
        offset = 0
        for mip in range(self.levels):
            w, h = width >> mip, height >> mip
            length = w*h*4
            color, light = [np.frombuffer(p, dtype=np.uint8, count=length, offset=offset).reshape(h, w, 4)
                            for p in self.payloads]
            self.assertTrue(np.all(light <= color[..., 3:4]))
            self.assertTrue(np.all(color[..., :3] <= color[..., 3:4]))
            allowed = np.zeros((h, w), dtype=bool)
            for x, y, rw, rh in self.rects:
                divisor = 1 << mip
                left, top = x//divisor, y//divisor
                right, bottom = (x+rw+divisor-1)//divisor, (y+rh+divisor-1)//divisor
                guard = allowed[top-1:bottom+1, left-1:right+1]
                self.assertFalse(guard.any(), f"mip {mip} neighboring sprite intersects guard")
                allowed[top:bottom, left:right] = True
            self.assertFalse(color[~allowed].any())
            self.assertFalse(light[~allowed].any())
            offset += length
        self.assertEqual(offset, len(self.payloads[0]))

    def test_profile_pools_and_landmarks(self):
        self.assertEqual(len(POOLS), len(LANDMARKS))
        self.assertEqual(len(POOLS), len(MEDIUM_LANDMARKS))
        exclusive = {"archive", "quarantine", "starport", "pressure"}
        used = set()
        for profile, (rings, landmarks) in enumerate(zip(POOLS, LANDMARKS), 2):
            self.assertEqual(len(rings), 3)
            self.assertEqual(len(landmarks), 3)
            medium = MODELS[MEDIUM_LANDMARKS[profile-2]]
            self.assertTrue(medium.landmark)
            self.assertIn(profile, medium.profiles)
            for pool, landmark in zip(rings, landmarks):
                self.assertEqual(len(pool), 6)
                self.assertTrue(MODELS[landmark].landmark)
                self.assertFalse(exclusive.intersection(MODELS[i].build.__name__ for i in pool))
                for asset in (*pool, landmark):
                    self.assertIn(profile, MODELS[asset].profiles)
                    used.add(asset)
        self.assertEqual(used, set(range(len(MODELS))))


if __name__ == "__main__":
    unittest.main()
