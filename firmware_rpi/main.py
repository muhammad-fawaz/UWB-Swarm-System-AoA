import argparse
import math
from pathlib import Path
import random
import pygame

import vehicles
from config import (
    BAUDRATE,
    BEEP_INTERVAL_MS,
    FPS,
    HEADING_STEP,
    RED_FLASH_INTERVAL_MS,
    WARNING_DISTANCE,
    WARNING_RELEASE_DISTANCE,
    YELLOW_FLASH_INTERVAL_MS,
    YELLOW_WARNING_DISTANCE,
)
from serial_comm import SerialCommunication, resolve_serial_port
from ui import MapRenderer
from utils import create_buzzer


def init_demo_fleet():
    """Populate initial forklifts for offline testing."""
    vehicles.reset_fleet()
    vehicles.update_pose('A4:F2', 0.0, 0.0, 0.0, is_self=True)
    vehicles.update_pose('B8:19', 12.0, 5.0, 90.0, is_self=False)
    vehicles.update_pose('C1:04', -8.0, 10.0, 200.0, is_self=False)


def refresh_demo_timestamps():
    """Keep demo forklifts alive so stale timeout doesn't prune them during testing."""
    own = vehicles.get_my_pose()
    vehicles.update_pose(
        vehicles.get_self_id() or 'A4:F2',
        own['x'],
        own['y'],
        own['live_heading'],
        is_self=True,
    )
    for v in list(vehicles.vehicles.values()):
        vehicles.update_pose(v['id'], v['x'], v['y'], v['heading'], is_self=False)


def main():
    parser = argparse.ArgumentParser(description='UWB Swarm Forklift Monitor')
    parser.add_argument(
        '--port',
        default=None,
        help='Serial port (e.g. COM10, /dev/serial0, /dev/ttyACM0, /dev/ttyUSB0)',
    )
    parser.add_argument('--baud', type=int, default=BAUDRATE, help='Serial baud rate')
    parser.add_argument('--demo', action='store_true', help='Run in offline demo mode')
    args = parser.parse_args()

    pygame.mixer.pre_init(44100, -16, 1, 512)
    pygame.init()

    screen = pygame.display.set_mode((0, 0), pygame.FULLSCREEN)
    pygame.display.set_caption('UWB Fullscreen Position Map')
    pygame.mouse.set_visible(False)
    clock = pygame.time.Clock()

    base_dir = Path(__file__).resolve().parent
    renderer = MapRenderer(screen, base_dir)
    buzzer = create_buzzer()

    comm = None
    demo_mode = args.demo

    if not demo_mode:
        port = resolve_serial_port(args.port)
        if port is None:
            print('No serial port found; starting in demo mode.')
            demo_mode = True
        else:
            try:
                comm = SerialCommunication(port=port, baudrate=args.baud)
                comm.start()
            except Exception as exc:
                print(f'Could not open {port} ({exc}); starting in demo mode.')
                demo_mode = True

    if demo_mode:
        init_demo_fleet()

    demo_counter = 3
    warning_active = False
    warning_started = 0
    last_beep = None
    running = True

    try:
        while running:
            # 1. Read serial telemetry or keep demo fleet alive
            if demo_mode:
                refresh_demo_timestamps()
            elif comm is not None:
                comm.update()

            # 2. Handle keyboard & quit events
            for event in pygame.event.get():
                if event.type == pygame.QUIT:
                    running = False
                elif event.type == pygame.KEYDOWN:
                    if event.key == pygame.K_ESCAPE:
                        running = False
                    elif event.key == pygame.K_LEFT:
                        vehicles.adjust_my_heading(-HEADING_STEP)
                    elif event.key == pygame.K_RIGHT:
                        vehicles.adjust_my_heading(HEADING_STEP)
                    elif event.key == pygame.K_r:
                        vehicles.reset_heading_override()
                    elif demo_mode and event.key in (pygame.K_t, pygame.K_y, pygame.K_n):
                        own = vehicles.get_my_pose()
                        test_dist = (
                            3.0
                            if event.key == pygame.K_t
                            else 8.0
                            if event.key == pygame.K_y
                            else 18.0
                        )
                        vehicles.update_pose(
                            'B8:19',
                            own['x'] + test_dist,
                            own['y'],
                            90.0,
                            is_self=False,
                        )
                    elif demo_mode and event.key == pygame.K_a:
                        # Spawn an additional forklift to test dynamic sprite assignment
                        demo_counter += 1
                        own = vehicles.get_my_pose()
                        angle = random.uniform(0, 2 * math.pi)
                        dist = random.uniform(6.0, 25.0)
                        vehicles.update_pose(
                            f'D{demo_counter:02d}',
                            own['x'] + dist * math.cos(angle),
                            own['y'] + dist * math.sin(angle),
                            random.uniform(0, 360),
                            is_self=False,
                        )

            # 3. Evaluate proximity warning state & hysteresis
            now = pygame.time.get_ticks()
            nearest = vehicles.nearest_distance()
            threshold = WARNING_RELEASE_DISTANCE if warning_active else WARNING_DISTANCE
            new_warning = nearest <= threshold

            if new_warning and not warning_active:
                warning_started = now
                last_beep = None
            if not new_warning and warning_active and buzzer is not None:
                buzzer.stop()

            warning_active = new_warning

            flash_on = None
            if warning_active:
                if ((now - warning_started) // RED_FLASH_INTERVAL_MS) % 2 == 0:
                    flash_on = 'red'
            elif nearest <= YELLOW_WARNING_DISTANCE:
                if (now // YELLOW_FLASH_INTERVAL_MS) % 2 == 0:
                    flash_on = 'yellow'

            if (
                warning_active
                and buzzer is not None
                and (last_beep is None or now - last_beep >= BEEP_INTERVAL_MS)
            ):
                buzzer.play()
                last_beep = now

            # 4. Render frame
            renderer.render_frame(
                flash_on=flash_on,
                warning_active=warning_active,
                nearest=nearest,
                demo_mode=demo_mode,
                audio_available=(buzzer is not None),
                serial_connected=(comm is not None and comm.connected),
            )
            pygame.display.flip()
            clock.tick(FPS)

    finally:
        if comm is not None:
            comm.close()
        if buzzer is not None:
            buzzer.stop()
        pygame.quit()


if __name__ == '__main__':
    main()