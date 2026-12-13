from datetime import datetime
import math
from pathlib import Path
import random
import pygame

import vehicles
from config import (
    BG,
    GRAY,
    GREEN,
    GREEN_DARK,
    GRID,
    ICON_SCALE,
    MAP_RANGE,
    MAX_DISTANCE,
    PANEL_BG,
    SELF_SPRITE_NAMES,
    WHITE,
    YELLOW,
)
from utils import status_color


class MapRenderer:
    def __init__(self, screen, base_dir):
        self.screen = screen
        self.width, self.height = screen.get_size()

        self.font_big = pygame.font.SysFont(None, 34)
        self.font_mid = pygame.font.SysFont(None, 26)
        self.font_small = pygame.font.SysFont(None, 20)
        self.font_tiny = pygame.font.SysFont(None, 17)

        self.self_sprite_cache, self.sprite_pool = self._load_sprite_pool(base_dir)
        self.assigned_sprites = {}  # Maps forklift ID -> index in self.sprite_pool

    def _load_sprite_pool(self, base_dir):
        """
        Load all forklift images in assets/, key out white backgrounds,
        and pre-cache 5-degree rotations for fast rendering.
        """
        assets_dir = Path(base_dir) / 'assets'
        if not assets_dir.exists():
            return None, []

        valid_exts = {'.jpg', '.jpeg', '.png', '.bmp'}
        files = sorted(
            p for p in assets_dir.iterdir() if p.is_file() and p.suffix.lower() in valid_exts
        )

        self_cache = None
        pool = []

        for path in files:
            try:
                img = pygame.image.load(str(path)).convert_alpha()
            except pygame.error:
                continue

            img = self._remove_white_background(img)
            scaled_w = max(1, int(32 * ICON_SCALE))
            scaled_h = max(1, int(52 * ICON_SCALE))
            img = pygame.transform.smoothscale(img, (scaled_w, scaled_h))

            rotated_cache = {
                angle: pygame.transform.rotate(img, -angle)
                for angle in range(0, 360, 5)
            }

            if path.name.lower() in SELF_SPRITE_NAMES and self_cache is None:
                self_cache = rotated_cache
            else:
                pool.append(rotated_cache)

        # If only one image existed and it was assigned to self, share it with the pool
        if not pool and self_cache is not None:
            pool.append(self_cache)

        return self_cache, pool

    @staticmethod
    def _remove_white_background(image):
        image = image.copy()
        image.lock()
        for x in range(image.get_width()):
            for y in range(image.get_height()):
                r, g, b, _ = image.get_at((x, y))
                if min(r, g, b) > 245:
                    image.set_at((x, y), (255, 255, 255, 0))
        image.unlock()
        return image

    def _get_sprite_index(self, vehicle_id):
        """Assign and remember a random unused sprite from assets/ for each forklift ID."""
        vid = str(vehicle_id)
        if vid not in self.assigned_sprites:
            used_indices = set(self.assigned_sprites.values())
            unused_indices = [
                i for i in range(len(self.sprite_pool)) if i not in used_indices
            ]
            choices = unused_indices if unused_indices else list(range(len(self.sprite_pool)))
            self.assigned_sprites[vid] = random.choice(choices)
        return self.assigned_sprites[vid]

    def draw_text(self, text, font, color, x, y):
        surface = font.render(str(text), True, color)
        self.screen.blit(surface, (int(x), int(y)))

    def draw_forklift(self, vid, pos, heading, is_self=False):
        display_angle = int(round(heading / 5.0) * 5) % 360

        if is_self and self.self_sprite_cache is not None:
            rotated = self.self_sprite_cache[display_angle]
            self.screen.blit(rotated, rotated.get_rect(center=(int(pos[0]), int(pos[1]))))
            return

        if not is_self and self.sprite_pool:
            idx = self._get_sprite_index(vid)
            rotated = self.sprite_pool[idx][display_angle]
            self.screen.blit(rotated, rotated.get_rect(center=(int(pos[0]), int(pos[1]))))
            return

        # Vector arrow fallback if no sprite images exist in assets/
        size = ICON_SCALE
        points = [
            (0, -20 * size),
            (-12 * size, 15 * size),
            (0, 9 * size),
            (12 * size, 15 * size),
        ]
        theta = math.radians(heading)
        transformed = [
            (
                int(pos[0] + px * math.cos(theta) - py * math.sin(theta)),
                int(pos[1] + px * math.sin(theta) + py * math.cos(theta)),
            )
            for px, py in points
        ]
        pygame.draw.polygon(self.screen, GREEN if is_self else WHITE, transformed)

    def draw_header(self):
        self.draw_text('FORKLIFT SWARM MONITOR', self.font_big, WHITE, 20, 12)
        self.draw_text('PROXIMITY WARNING SYSTEM', self.font_small, GRAY, 20, 45)
        self.draw_text(
            datetime.now().strftime('%H:%M:%S'),
            self.font_small,
            WHITE,
            self.width - 95,
            20,
        )

    def draw_map(self, flash_on=None):
        panel = pygame.Rect(18, 78, self.width - 36, self.height - 96)
        panel_color = PANEL_BG
        if flash_on == 'red':
            panel_color = (255, 60, 60)
        elif flash_on == 'yellow':
            panel_color = (255, 220, 60)

        pygame.draw.rect(self.screen, panel_color, panel, border_radius=8)
        pygame.draw.rect(self.screen, GREEN_DARK, panel, 2, border_radius=8)

        map_rect = pygame.Rect(
            panel.x + 18, panel.y + 18, panel.width - 36, panel.height - 36
        )
        map_color = BG
        if flash_on == 'red':
            map_color = (255, 80, 80)
        elif flash_on == 'yellow':
            map_color = (255, 230, 80)

        pygame.draw.rect(self.screen, map_color, map_rect)
        center = map_rect.center
        margin = 2
        scale = min(
            (map_rect.width / 2 - margin) / MAP_RANGE,
            (map_rect.height / 2 - margin) / MAP_RANGE,
        )

        # Coordinate grid (every 5 m across full inner box)
        max_gx = int((map_rect.width / 2) / (5.0 * scale)) + 1
        for i in range(-max_gx, max_gx + 1):
            px = round(center[0] + i * 5.0 * scale)
            if map_rect.left <= px <= map_rect.right:
                pygame.draw.line(self.screen, GRID, (px, map_rect.top), (px, map_rect.bottom))

        max_gy = int((map_rect.height / 2) / (5.0 * scale)) + 1
        for i in range(-max_gy, max_gy + 1):
            py = round(center[1] - i * 5.0 * scale)
            if map_rect.top <= py <= map_rect.bottom:
                pygame.draw.line(self.screen, GRID, (map_rect.left, py), (map_rect.right, py))

        # Colored distance rings (5 m, 10 m, 20 m, 30 m)
        for radius_m, circle_color in [
            (5.0, (255, 0, 0)),
            (10.0, (255, 200, 0)),
            (20.0, (0, 160, 0)),
            (30.0, (0, 160, 0)),
        ]:
            radius_px = round(radius_m * scale)
            pygame.draw.circle(self.screen, circle_color, center, radius_px, 4)
            self.draw_text(
                f'{radius_m:g} m',
                self.font_tiny,
                circle_color,
                center[0] + radius_px + 5,
                center[1] - 22,
            )

        # Center crosshairs
        pygame.draw.line(
            self.screen, GRAY, (map_rect.left, center[1]), (map_rect.right, center[1]), 2
        )
        pygame.draw.line(
            self.screen, GRAY, (center[0], map_rect.top), (center[0], map_rect.bottom), 2
        )

        # Vehicles clipped to inner map box
        old_clip = self.screen.get_clip()
        self.screen.set_clip(map_rect)

        # Plot other forklifts relative to own pose (x - x0, y - y0) and (theta - theta0)
        for v in vehicles.get_other_vehicles():
            x_rel, y_rel = vehicles.relative_position(v['x'], v['y'])
            if math.hypot(x_rel, y_rel) > MAX_DISTANCE:
                continue

            px = center[0] + x_rel * scale
            py = center[1] - y_rel * scale
            if not map_rect.collidepoint(px, py):
                continue

            rel_angle = vehicles.relative_heading(v['heading'])
            self.draw_forklift(v['id'], (px, py), rel_angle, is_self=False)
            self.draw_text(
                str(v['id']),
                self.font_small,
                status_color(v['distance']),
                px + 29,
                py + 25,
            )

        # Draw own forklift fixed at center pointing straight up
        self_id = vehicles.get_self_id() or 'SELF'
        self.draw_forklift(self_id, center, 0.0, is_self=True)
        self.draw_text('YOU', self.font_small, GREEN, center[0] + 29, center[1] + 25)

        self.screen.set_clip(old_clip)

    def draw_warning_banner(self, nearest):
        label = f'WARNING!  VEHICLE NEARBY: {nearest:.2f} m'
        surface = self.font_big.render(label, True, WHITE)
        rect = surface.get_rect(midtop=(self.width // 2, 10))
        pygame.draw.rect(self.screen, (155, 20, 25), rect.inflate(20, 10), border_radius=5)
        self.screen.blit(surface, rect)

    def draw_status_footer(self, demo_mode, audio_available, serial_connected):
        if demo_mode:
            self.draw_text(
                'DEMO MODE | T: near / Y: mid / N: far / A: add forklift',
                self.font_small,
                YELLOW,
                20,
                self.height - 20,
            )
        elif not serial_connected:
            self.draw_text(
                'SERIAL DISCONNECTED',
                self.font_small,
                YELLOW,
                20,
                self.height - 20,
            )

        if not audio_available:
            self.draw_text(
                'AUDIO UNAVAILABLE',
                self.font_small,
                YELLOW,
                self.width - 180,
                self.height - 20,
            )

    def render_frame(
        self,
        flash_on,
        warning_active,
        nearest,
        demo_mode,
        audio_available,
        serial_connected,
    ):
        if flash_on == 'red':
            self.screen.fill((255, 60, 60))
        elif flash_on == 'yellow':
            self.screen.fill((255, 220, 60))
        else:
            self.screen.fill(BG)

        self.draw_header()

        if vehicles.has_self():
            self.draw_map(flash_on)
        else:
            self.draw_text(
                'WAITING FOR OWN VEHICLE DATA (ID, x, y, theta, true)',
                self.font_big,
                YELLOW,
                20,
                100,
            )

        if warning_active:
            self.draw_warning_banner(nearest)

        self.draw_status_footer(demo_mode, audio_available, serial_connected)