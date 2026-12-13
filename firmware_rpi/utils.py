import math
from array import array
import pygame

from config import (
    BUZZER_FREQUENCY,
    BUZZER_VOLUME,
    GREEN,
    RED,
    WARNING_DISTANCE,
    YELLOW,
    YELLOW_WARNING_DISTANCE,
)


def status_color(dist):
    """Return alert color based on proximity distance."""
    if dist <= WARNING_DISTANCE:
        return RED
    if dist <= YELLOW_WARNING_DISTANCE:
        return YELLOW
    return GREEN


def create_buzzer():
    """Synthesize a 250ms 1kHz warning tone."""
    try:
        if pygame.mixer.get_init() is None:
            pygame.mixer.init(44100, -16, 1, 512)
        rate, fmt, channels = pygame.mixer.get_init()
        if fmt != -16:
            raise RuntimeError('16-bit audio required')

        samples = array('h')
        duration_samples = int(rate * 0.25)
        fade_samples = rate * 0.01

        for i in range(duration_samples):
            fade = min(1.0, i / fade_samples, (duration_samples - i) / fade_samples)
            val = int(
                32767
                * BUZZER_VOLUME
                * fade
                * math.sin(2 * math.pi * BUZZER_FREQUENCY * i / rate)
            )
            samples.extend([val] * channels)

        return pygame.mixer.Sound(buffer=samples.tobytes())
    except (pygame.error, RuntimeError) as exc:
        print(f'Audio unavailable: {exc}')
        return None