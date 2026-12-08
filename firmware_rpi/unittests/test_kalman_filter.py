import math
import unittest
import numpy as np
from kalman_filter import KalmanFilter as KF


class TestKalmanFilter(unittest.TestCase):

    def test_coordinate_round_trip(self) -> None:
        """Polar -> Cartesian -> Polar should recover original values across quadrants."""
        test_cases = [
            (5.0, 0.0),
            (4.2, 35.0),
            (6.0, -45.0),
            (3.5, 135.0),
            (7.1, -150.0),
        ]
        for r, theta in test_cases:
            x, y = KF.polar_to_cartesian(r, theta)
            r_out, theta_out = KF.cartesian_to_polar(x, y)
            self.assertAlmostEqual(r_out, r, places=6)
            self.assertAlmostEqual(theta_out, theta, places=6)

    def test_initialization(self) -> None:
        """State should start at initial (x, y) with zero velocity."""
        kf = KF(r=4.0, theta=30.0)
        expected_x = 4.0 * math.cos(math.radians(30.0))
        expected_y = 4.0 * math.sin(math.radians(30.0))

        np.testing.assert_allclose(
            kf.state,
            [expected_x, expected_y, 0.0, 0.0],
            atol=1e-6,
        )
        self.assertEqual(kf.P.shape, (4, 4))

    def test_predict_kinematics_and_uncertainty(self) -> None:
        """predict(dt) should advance position by v*dt and increase uncertainty P."""
        kf = KF(r=2.0, theta=0.0)
        # Manually inject known velocity: vx = 2.0 m/s, vy = -1.0 m/s
        kf.state[2] = 2.0
        kf.state[3] = -1.0

        p_before = kf.P.copy()
        kf.predict(dt=0.5)

        # Position should move from (2.0, 0.0) -> (3.0, -0.5)
        self.assertAlmostEqual(kf.state[0], 3.0, places=6)
        self.assertAlmostEqual(kf.state[1], -0.5, places=6)
        # Velocity remains constant during predict
        self.assertAlmostEqual(kf.state[2], 2.0, places=6)
        self.assertAlmostEqual(kf.state[3], -1.0, places=6)
        # Position variance should grow while coasting blind
        self.assertGreater(kf.P[0, 0], p_before[0, 0])
        self.assertGreater(kf.P[1, 1], p_before[1, 1])

    def test_update_shrinks_uncertainty(self) -> None:
        """update() should reduce position covariance P after receiving a packet."""
        kf = KF(r=5.0, theta=20.0)
        kf.predict(dt=0.1)
        p_after_predict = kf.P.copy()

        kf.update(real_r=5.05, real_theta_deg=20.5)
        self.assertLess(kf.P[0, 0], p_after_predict[0, 0])
        self.assertLess(kf.P[1, 1], p_after_predict[1, 1])

    def test_velocity_convergence_on_noisy_forklift(self) -> None:
        """Filter should infer (vx, vy) from noisy polar position updates alone."""
        rng = np.random.default_rng(42)
        dt = 0.05  # 20 Hz UWB update rate
        true_x, true_y = 4.0, 2.0
        true_vx, true_vy = 1.5, -0.5

        r0, theta0 = KF.cartesian_to_polar(true_x, true_y)
        kf = KF(r=r0, theta=theta0)

        for _ in range(40):  # Simulate 2.0 seconds of motion
            true_x += true_vx * dt
            true_y += true_vy * dt

            true_r, true_theta = KF.cartesian_to_polar(true_x, true_y)
            noisy_r = true_r + rng.normal(0.0, 0.15)
            noisy_theta = true_theta + rng.normal(0.0, 4.0)

            kf.predict(dt)
            kf.update(noisy_r, noisy_theta)

        # Position should track close to ground truth despite angular noise
        self.assertAlmostEqual(kf.state[0], true_x, delta=0.35)
        self.assertAlmostEqual(kf.state[1], true_y, delta=0.35)
        # Hidden velocity states should converge near (1.5, -0.5) m/s
        self.assertAlmostEqual(kf.state[2], true_vx, delta=0.40)
        self.assertAlmostEqual(kf.state[3], true_vy, delta=0.40)

    def test_near_zero_range_does_not_crash(self) -> None:
        """Clamping r >= 0.3m should prevent a singular matrix error near origin."""
        kf = KF(r=1.0, theta=0.0)
        kf.predict(dt=0.05)
        kf.update(real_r=0.01, real_theta_deg=45.0)

        r_filt, theta_filt = kf.get_polar()
        self.assertFalse(math.isnan(r_filt))
        self.assertFalse(math.isnan(theta_filt))


if __name__ == "__main__":
    unittest.main()