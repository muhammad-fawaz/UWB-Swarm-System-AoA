# Serial communication
SERIAL_CANDIDATES = ('COM10', '/dev/serial0', '/dev/ttyACM0', '/dev/ttyUSB0')
BAUDRATE = 115200
SEND_START_COMMAND = True

# Fleet tracking & map scale
STALE_TIMEOUT_S = 3.0
MAX_DISTANCE = 30.0
MAP_RANGE = 30.0
DEFAULT_HEADING = 0.0
HEADING_STEP = 10.0  # Degrees per key press

# Warning thresholds & timing (center-to-center distance in meters)
WARNING_DISTANCE = 5.0
WARNING_RELEASE_DISTANCE = 5.5
YELLOW_WARNING_DISTANCE = 10.0
YELLOW_FLASH_INTERVAL_MS = 500
RED_FLASH_INTERVAL_MS = 200
BEEP_INTERVAL_MS = 1000

# Visual & audio settings
ICON_SCALE = 1.5
BUZZER_FREQUENCY = 1000
BUZZER_VOLUME = 0.35
FPS = 30

# Color palette (light theme; WHITE kept as black ink to match existing map theme)
BG = (255, 255, 255)
PANEL_BG = (245, 245, 245)
GREEN = (0, 130, 70)
GREEN_DARK = (100, 100, 100)
YELLOW = (180, 120, 0)
RED = (200, 0, 0)
WHITE = (0, 0, 0)
GRAY = (80, 80, 80)
GRID = (210, 210, 210)

# Preferred sprite filename for own vehicle (if present in assets/)
SELF_SPRITE_NAMES = ('green_forklift.jpg', 'green_forklift.png')