"""Reconstruye la trayectoria 3D del vuelo del 2026-11-22 a partir del log de la SD.

Integra la IMU con el mismo método que el firmware (flight/inertial.cpp): nivela con la gravedad medida en la rampa,
sigue la orientación con el giróscopo y integra la aceleración en el marco del suelo. A diferencia del firmware, no
se detiene en el apogeo y también integra las dos componentes horizontales.

Uso: python3 trayectoria.py CGS00006.BIN
Escribe trayectoria.csv y datos.tex en la carpeta de este script.
"""

import csv
import math
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[2]
G = 9.80665
WRAP_US = 2**32
# Del flight_config del log.
REST_TOLERANCE_G = 0.1
REST_MS = 200
PAD_LEVEL_MS = 500
CONFIRM_ALT_M = 10
# Todas las muestras: a 50 Hz se pierde el pico de la explosión.
PLOT_EVERY = 1


def decode(path):
	"""Devuelve los registros del log en orden de archivo, con el reloj desenrollado una sola vez para todos."""
	out = subprocess.run(
		["node", "--disable-warning=ExperimentalWarning", str(REPO / "tools/src/cli.ts"), "decode", str(path)],
		check=True, capture_output=True, text=True).stdout
	records, previous, wraps = [], None, 0
	for line in out.splitlines():
		match = re.match(r"^(\d+\.\d+) (\S+) (.*)$", line)
		if not match:
			continue
		raw_us = round(float(match.group(1)) * 1e6) % WRAP_US
		if previous is not None and raw_us < previous - 1_000_000:
			wraps += 1
		previous = raw_us
		fields = dict(kv.split("=", 1) for kv in match.group(3).split() if "=" in kv)
		records.append(((raw_us + wraps * WRAP_US) / 1e6, match.group(2), fields))
	return records


def qmul(a, b):
	w1, x1, y1, z1 = a
	w2, x2, y2, z2 = b
	return [w1 * w2 - x1 * x2 - y1 * y2 - z1 * z2, w1 * x2 + x1 * w2 + y1 * z2 - z1 * y2,
	        w1 * y2 - x1 * z2 + y1 * w2 + z1 * x2, w1 * z2 + x1 * y2 - y1 * x2 + z1 * w2]


def rotate(q, v):
	return qmul(qmul(q, [0.0] + v), [q[0], -q[1], -q[2], -q[3]])[1:]


def level(pad):
	"""Como VerticalInertial::level: la rotación más corta que lleva la gravedad medida a +z."""
	g = math.sqrt(sum(c * c for c in pad))
	ux, uy, uz = (c / g for c in pad)
	q = [1.0 + uz, uy, -ux, 0.0]
	n = math.sqrt(sum(c * c for c in q))
	return [c / n for c in q], g


def main():
	records = decode(sys.argv[1])
	states = [(t, f) for t, kind, f in records if kind == "state"]
	armed_t = [t for t, f in states if f["to"] == "ARMED"][-1]
	calib = [f for t, kind, f in records if kind == "calib" and t == armed_t][0]
	bias = [int(calib[k]) for k in ("gx_bias", "gy_bias", "gz_bias")]
	event_t = {f["to"]: t for t, f in states if t >= armed_t}

	imu = []
	for t, kind, f in records:
		if kind != "imu0" or t < armed_t:
			continue
		scale = float(f["gx_rads"]) / int(f["gx"]) if int(f["gx"]) else None
		imu.append((t, [float(f[k]) for k in ("ax_ms2", "ay_ms2", "az_ms2")],
		            [int(f[k]) for k in ("gx", "gy", "gz")], float(f["a_g"])))
	gyro_scale = math.radians(1 / 16.4)

	# En la rampa, como el firmware: gravedad filtrada con las muestras en reposo, e integración desde la primera
	# muestra fuera del reposo. Solo REST_MS seguidos en reposo la vuelven a empezar.
	pad, q, g = None, None, None
	integrating, rest_since, start = False, None, None
	launch_t = event_t["IN_FLIGHT"]
	for i, (t, a, w, a_g) in enumerate(imu):
		if t >= launch_t:
			break
		at_rest = abs(a_g - 1) <= REST_TOLERANCE_G
		if not at_rest:
			rest_since = None
			if not integrating:
				integrating, start = True, i
		elif rest_since is None:
			rest_since = t
		if integrating and rest_since is not None and (t - rest_since) * 1000 >= REST_MS:
			integrating = False
		if integrating:
			continue
		dt = t - imu[i - 1][0] if pad else 0
		weight = min(1.0, dt * 1000 / PAD_LEVEL_MS) if pad else 1.0
		pad = [p + weight * (c - p) for p, c in zip(pad, a)] if pad else list(a)
		q, g = level(pad)

	ignition_t = imu[start][0]
	pos, vel = [0.0, 0.0, 0.0], [0.0, 0.0, 0.0]
	path = [(ignition_t, list(pos), list(vel), imu[start][3])]
	for i in range(start, len(imu)):
		t, a, w_raw, a_g = imu[i]
		dt = t - imu[i - 1][0]
		w = [(r - b) * gyro_scale for r, b in zip(w_raw, bias)]
		rate = math.sqrt(sum(c * c for c in w))
		if rate > 0:
			s = math.sin(0.5 * rate * dt) / rate
			q = qmul(q, [math.cos(0.5 * rate * dt)] + [c * s for c in w])
			n = math.sqrt(sum(c * c for c in q))
			q = [c / n for c in q]
		acc = rotate(q, a)
		acc[2] -= g
		new_vel = [v + c * dt for v, c in zip(vel, acc)]
		pos = [p + 0.5 * (v + nv) * dt for p, v, nv in zip(pos, vel, new_vel)]
		vel = new_vel
		path.append((t, list(pos), list(vel), a_g))

	def at(t_event):
		return min(path, key=lambda p: abs(p[0] - t_event))

	peak = max(path, key=lambda p: p[1][2])
	fastest = max(path, key=lambda p: p[2][2])
	confirm = next(p for p in path if p[0] >= launch_t and p[1][2] >= CONFIRM_ALT_M)
	thrust_peak = max((p for p in path if p[0] < launch_t + 3), key=lambda p: p[3])
	burnout = next(p for p in path if p[0] > thrust_peak[0] and p[3] < 0.2)
	blast = max((p for p in path if p[0] > event_t["APOGEE"]), key=lambda p: p[3])
	events = [
		("Encendido del motor", path[0]),
		("Despegue detectado", at(launch_t)),
		("Vuelo confirmado (10 m)", confirm),
		("Velocidad máxima", fastest),
		("Fin de la propulsión", burnout),
		("Altura máxima", peak),
		("Apogeo detectado: orden al drogue", at(event_t["APOGEE"])),
		("Explosión de la carga del drogue", blast),
		("Orden al main (sin explosión)", at(event_t["DESCENT"])),
		("Último dato (impacto)", path[-1]),
	]

	with open(HERE / "trayectoria.csv", "w", newline="") as f:
		out = csv.writer(f)
		out.writerow(["t", "x", "y", "z", "vz", "ag"])
		for j, (t, p, v, a_g) in enumerate(path):
			if j % PLOT_EVERY == 0 or j == len(path) - 1:
				out.writerow([f"{t - ignition_t:.3f}", f"{p[0]:.2f}", f"{p[1]:.2f}", f"{p[2]:.2f}", f"{v[2]:.2f}",
				              f"{a_g:.3f}"])

	with open(HERE / "eventos.csv", "w", newline="") as f:
		out = csv.writer(f)
		out.writerow(["n", "evento", "t", "x", "y", "z", "vz", "ag"])
		for n, (name, (t, p, v, a_g)) in enumerate(events, 1):
			out.writerow([n, name, f"{t - ignition_t:.2f}", f"{p[0]:.1f}", f"{p[1]:.1f}", f"{p[2]:.1f}",
			              f"{v[2] + 0.0:.1f}".replace("-0.0", "0.0"), f"{a_g:.2f}"])

	horizontal = math.hypot(path[-1][1][0], path[-1][1][1])
	peak_horizontal = math.hypot(peak[1][0], peak[1][1])
	with open(HERE / "datos.tex", "w") as f:
		f.write("% Generado por trayectoria.py: no editar a mano.\n")
		f.write(f"\\newcommand{{\\alturaMax}}{{{peak[1][2]:.0f}}}\n")
		f.write(f"\\newcommand{{\\tAlturaMax}}{{{peak[0] - ignition_t:.2f}}}\n")
		f.write(f"\\newcommand{{\\velMax}}{{{fastest[2][2]:.1f}}}\n")
		f.write(f"\\newcommand{{\\aMax}}{{{thrust_peak[3]:.1f}}}\n")
		f.write(f"\\newcommand{{\\tPropulsion}}{{{burnout[0] - ignition_t:.1f}}}\n")
		f.write(f"\\newcommand{{\\aExplosion}}{{{blast[3]:.2f}}}\n")
		f.write(f"\\newcommand{{\\dHorizApogeo}}{{{peak_horizontal:.0f}}}\n")
		f.write(f"\\newcommand{{\\dHorizFinal}}{{{horizontal:.0f}}}\n")
		f.write(f"\\newcommand{{\\zFinal}}{{{path[-1][1][2]:.0f}}}\n")
		f.write(f"\\newcommand{{\\tFinal}}{{{path[-1][0] - ignition_t:.2f}}}\n")
		f.write(f"\\newcommand{{\\gPad}}{{{g / G:.3f}}}\n")

	for n, (name, (t, p, v, a_g)) in enumerate(events, 1):
		print(f"{n:2} {name:38} t={t - ignition_t:6.2f}  x={p[0]:7.1f} y={p[1]:7.1f} z={p[2]:6.1f}  vz={v[2]:6.1f}  a={a_g:.2f} g")


if __name__ == "__main__":
	main()
