"""Локальное обслуживание TubeBias через USB CDC."""
import argparse
import math
import time
import serial

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("port")
parser.add_argument("command", nargs="+")
parser.add_argument("--ratio", nargs="+", type=float, help="Один общий коэффициент деления или четыре для IN5…IN8")
args = parser.parse_args()
command = " ".join(args.command)
if command not in ["CLIMATE", "VOLTS", "STATUS", "CAL NEXT", *[f"RESET {c}" for c in range(1,5)]]:
    parser.error("CLIMATE, VOLTS, STATUS, CAL NEXT или RESET 1…4")
ratios = args.ratio
if ratios:
    if command != "VOLTS" or len(ratios) not in (1, 4) or any(not math.isfinite(k) or k < 1 for k in ratios):
        parser.error("Для VOLTS задайте один или четыре коэффициента не меньше 1")
    if len(ratios) == 1:
        ratios *= 4
with serial.Serial(args.port, 115200, timeout=2) as port:
    time.sleep(.3)
    port.reset_input_buffer()
    port.write((command+"\n").encode("ascii"))
    reply = port.readline().decode("ascii", errors="replace").strip()
    prefixes = {"STATUS": "cycles=", "VOLTS": "ADC_V=", "CLIMATE": "CLIMATE="}
    if not reply.startswith(prefixes.get(command, "OK")):
        raise SystemExit("Нет подтверждения. Проверьте порт и состояние RUN.")
    if command == "CLIMATE":
        labels = ("Воздух", "Влажность", "Точка росы", "Трансформатор",
                  "Радиатор слева", "Радиатор справа", "Макс. воздух",
                  "Макс. трансформатор", "Макс. слева", "Макс. справа")
        try:
            values = [int(x) for x in reply[len("CLIMATE="):].split()]
        except ValueError:
            raise SystemExit("Повреждён ответ датчиков")
        if len(values) != len(labels):
            raise SystemExit("Неполный ответ датчиков")
        for index, (label, raw) in enumerate(zip(labels, values)):
            unit = "% RH" if index == 1 else "°C"
            value = "нет данных" if raw == -32768 else f"{raw / 100:.2f} {unit}"
            print(f"{label:<24} {value}")
    else:
        print(reply)
    if command == "VOLTS":
        labels = (
            "Анод выходной лампы слева",
            "Анод драйвера левого канала",
            "Анод выходной лампы справа",
            "Анод драйвера правого канала",
        )
        readings = reply[len("ADC_V="):].split()
        if len(readings) != len(labels):
            raise SystemExit("Неполный ответ АЦП")
        print("Напряжения на входах АЦП до пересчёта по делителям")
        for pin, (label, raw) in enumerate(zip(labels, readings), 5):
            value = "насыщение" if raw.lower() == "nan" else f"{float(raw):.6f} В"
            if ratios and math.isfinite(float(raw)):
                k = ratios[pin-5]
                value += f"  →  {float(raw)*k:.2f} В (×{k:g})"
            print(f"IN{pin}  {label}  {value}")
