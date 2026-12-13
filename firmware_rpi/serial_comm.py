from pathlib import Path
import vehicles
from config import BAUDRATE, SEND_START_COMMAND, SERIAL_CANDIDATES

try:
    import serial
except ImportError:
    serial = None


def resolve_serial_port(requested_port=None):
    """Return requested serial port or the first available candidate port."""
    if requested_port:
        return requested_port

    for candidate in SERIAL_CANDIDATES:
        if candidate.upper().startswith('COM'):
            if serial is not None:
                try:
                    probe = serial.Serial(candidate, BAUDRATE, timeout=0)
                    probe.close()
                    return candidate
                except (serial.SerialException, OSError):
                    continue
        elif Path(candidate).exists():
            return candidate

    return None


def _parse_bool(token):
    value = token.strip().lower()
    if value in ('true', '1', 'yes'):
        return True
    if value in ('false', '0', 'no'):
        return False
    raise ValueError(f'Invalid boolean token: {token!r}')


class SerialCommunication:
    def __init__(self, port, baudrate=BAUDRATE):
        if serial is None:
            raise RuntimeError('pyserial is not installed')
        self.port = port
        self.ser = serial.Serial(port, baudrate=baudrate, timeout=0)
        self._buffer = bytearray()
        self.connected = True

    def start(self):
        self.ser.reset_input_buffer()
        if SEND_START_COMMAND:
            self.ser.write(b'START\n')

    def update(self, max_lines=50):
        """Read available serial bytes and parse 'ID, x, y, theta, bool' packets."""
        if not self.connected or not self.ser.is_open:
            return

        try:
            waiting = self.ser.in_waiting
            if waiting > 0:
                self._buffer.extend(self.ser.read(min(waiting, 4096)))
        except (serial.SerialException, OSError) as exc:
            print(f'Serial connection lost on {self.port}: {exc}')
            self.connected = False
            return

        if len(self._buffer) > 4096:
            self._buffer.clear()

        processed = 0
        while b'\n' in self._buffer and processed < max_lines:
            raw_line, _, remaining = self._buffer.partition(b'\n')
            self._buffer = bytearray(remaining)
            processed += 1

            line = raw_line.decode('utf-8', errors='replace').strip()
            if not line:
                continue

            parts = [item.strip() for item in line.split(',')]
            if len(parts) != 5:
                continue

            vid, x_str, y_str, theta_str, self_str = parts
            try:
                is_self = _parse_bool(self_str)
            except ValueError:
                continue

            vehicles.update_pose(vid, x_str, y_str, theta_str, is_self=is_self)

    def close(self):
        self.connected = False
        if self.ser is not None and self.ser.is_open:
            self.ser.close()