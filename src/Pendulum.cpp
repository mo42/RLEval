#include <algorithm>
#include <cmath>
#include <numbers>

#include <rleval/worlds/Pendulum.h>

namespace rleval {

namespace {
constexpr double gravity = 10.0;
constexpr double mass = 1.0;
constexpr double length = 1.0;
constexpr double dt = 0.05;

Vector observe(double theta, double thetaDot) {
  Vector state(3);
  state << std::cos(theta), std::sin(theta), thetaDot / Pendulum::maxSpeed;
  return state;
}
} // namespace

Vector Pendulum::reset(Rng& rng) const {
  return observe(uniform(rng, -std::numbers::pi, std::numbers::pi),
                 uniform(rng, -1.0, 1.0));
}

Step Pendulum::step(const Vector& state, double action, Rng&) const {
  const double theta = std::atan2(state(1), state(0)); // in [-pi, pi]
  const double thetaDot = state(2) * maxSpeed;
  const double torque = maxTorque * std::clamp(action, -1.0, 1.0);
  // Semi-implicit Euler exactly as in Gymnasium's Pendulum-v1.
  const double nextThetaDot =
      std::clamp(thetaDot + (3.0 * gravity / (2.0 * length) * std::sin(theta) +
                             3.0 / (mass * length * length) * torque) *
                                dt,
                 -maxSpeed, maxSpeed);
  Step step;
  step.state = observe(theta + nextThetaDot * dt, nextThetaDot);
  step.reward =
      -(theta * theta + 0.1 * thetaDot * thetaDot + 0.001 * torque * torque);
  return step;
}

} // namespace rleval
