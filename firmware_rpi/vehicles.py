import math
import time

from config import DEFAULT_HEADING, STALE_TIMEOUT_S

_self_id = None
_has_self = False
_heading_override = False

_my_pose = {
    'x': 0.0,
    'y': 0.0,
    'heading': DEFAULT_HEADING,
    'live_heading': DEFAULT_HEADING,
}

# Dynamic dictionary keyed by forklift ID:
# { "B8:19": {"id": "B8:19", "x": ..., "y": ..., "heading": ..., "distance": ..., "last_seen": ...} }
vehicles = {}


def reset_fleet():
    """Clear all tracked forklifts and reset self-state."""
    global _self_id, _has_self, _heading_override
    _self_id = None
    _has_self = False
    _heading_override = False
    _my_pose.update(
        x=0.0,
        y=0.0,
        heading=DEFAULT_HEADING,
        live_heading=DEFAULT_HEADING,
    )
    vehicles.clear()


def has_self():
    return _has_self


def get_self_id():
    return _self_id


def get_my_pose():
    return _my_pose


def get_my_heading():
    return _my_pose['heading']


def adjust_my_heading(delta_deg):
    """Manually offset heading for testing with LEFT/RIGHT keys."""
    global _heading_override
    _heading_override = True
    _my_pose['heading'] = (_my_pose['heading'] + float(delta_deg)) % 360.0


def reset_heading_override():
    """Restore heading to the latest value received from own vehicle serial packets."""
    global _heading_override
    _heading_override = False
    _my_pose['heading'] = _my_pose['live_heading']


def update_pose(vehicle_id, x, y, theta, is_self=False):
    """Update either own vehicle pose (is_self=True) or a neighbor forklift (is_self=False)."""
    global _self_id, _has_self

    vid = str(vehicle_id).strip()
    if not vid:
        return False

    try:
        fx, fy, ftheta = float(x), float(y), float(theta) % 360.0
    except (TypeError, ValueError):
        return False

    if not all(map(math.isfinite, (fx, fy, ftheta))):
        return False

    if is_self:
        _self_id = vid
        _has_self = True
        vehicles.pop(vid, None)  # Never plot self as an external forklift

        _my_pose['x'] = fx
        _my_pose['y'] = fy
        _my_pose['live_heading'] = ftheta
        if not _heading_override:
            _my_pose['heading'] = ftheta

        # Recompute distances to all tracked neighbors whenever self moves
        for neighbor in vehicles.values():
            neighbor['distance'] = math.hypot(neighbor['x'] - fx, neighbor['y'] - fy)
        return True

    # Ignore packets matching our own ID if flagged false
    if vid == _self_id:
        return False

    dist = math.hypot(fx - _my_pose['x'], fy - _my_pose['y'])
    vehicles[vid] = {
        'id': vid,
        'x': fx,
        'y': fy,
        'heading': ftheta,
        'distance': dist,
        'last_seen': time.monotonic(),
    }
    return True


def prune_stale_vehicles():
    """Remove forklifts that have not sent an update within STALE_TIMEOUT_S."""
    now = time.monotonic()
    stale_ids = [
        vid
        for vid, v in vehicles.items()
        if vid == _self_id or (now - v['last_seen']) > STALE_TIMEOUT_S
    ]
    for vid in stale_ids:
        del vehicles[vid]


def get_other_vehicles():
    """Return active neighbor forklifts sorted consistently by ID."""
    prune_stale_vehicles()
    active = list(vehicles.values())
    active.sort(
        key=lambda item: (0, int(item['id'])) if item['id'].isdigit() else (1, item['id'])
    )
    return active


def relative_position(other_x, other_y):
    """
    Compute (right_m, forward_m) relative to own vehicle in heading-up screen space.
    When my_heading == 0 deg, this equals (x - x0, y - y0).
    """
    dx = other_x - _my_pose['x']
    dy = other_y - _my_pose['y']
    theta_rad = math.radians(_my_pose['heading'])

    right_m = dx * math.cos(theta_rad) - dy * math.sin(theta_rad)
    forward_m = dx * math.sin(theta_rad) + dy * math.cos(theta_rad)
    return right_m, forward_m


def relative_heading(other_theta):
    """Compute arrow orientation relative to own heading: (theta - theta0) mod 360."""
    return (other_theta - _my_pose['heading']) % 360.0


def nearest_distance():
    """Return distance in meters to the closest active neighbor, or inf if none."""
    if not _has_self:
        return math.inf
    others = get_other_vehicles()
    return min((v['distance'] for v in others), default=math.inf)