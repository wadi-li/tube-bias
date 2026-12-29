"""Восстановление MP4 из частей. Python 3."""
from pathlib import Path
import hashlib

root = Path(__file__).resolve().parent
hashes = {
    "TubeBias-EL34-web.mp4": "5c7af572d5654029dd1298fe7ff056831e1c12e7c921948bd781c88cc3277004",
    "TubeBias-EL34.mp4": "2db86a78cff8b2f63d4624425b9529d3b2c2c437e727cc290bfccfacda144f42",
}
for name, expected in hashes.items():

    parts = sorted((root / "parts").glob(name + ".part*"))
    if not parts:
        raise SystemExit("Нет частей " + name)
    data = b"".join(p.read_bytes() for p in parts)
    if hashlib.sha256(data).hexdigest() != expected:
        raise SystemExit("Ошибка SHA-256 " + name)
    target = root / name
    if target.exists() and target.read_bytes() != data:
        raise SystemExit("Файл уже существует " + name)
    target.write_bytes(data)
    print(target)
