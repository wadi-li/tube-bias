# Исключить локальные пути из диагностических строк ESP32.
from pathlib import Path

Import("env")

home = Path.home()
for prefix in sorted({str(home), home.as_posix()}):
    env.Append(CCFLAGS=["-fmacro-prefix-map=" + prefix + "=~"])
