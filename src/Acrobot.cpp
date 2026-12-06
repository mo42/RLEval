#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

#include <rleval/worlds/Acrobot.h>

namespace rleval {

namespace {
using Angles = std::array<double, 4>; // theta1, theta2, theta1Dot, theta2Dot

constexpr double pi = std::numbers::pi;
constexpr double linkLength1 = 1.0;
constexpr double linkMass1 = 1.0;
constexpr double linkMass2 = 1.0;
constexpr double linkCom1 = 0.5;
constexpr double linkCom2 = 0.5;
constexpr double linkMoi = 1.0;
constexpr double gravity = 9.8;
constexpr double dt = 0.2;
constexpr double maxVelocity1 = 4.0 * pi;
constexpr double maxVelocity2 = 9.0 * pi;

/** Equations of motion ("book" variant of Sutton & Barto, as Gymnasium). */
Angles derivative(const Angles& s, double torque) {
  const double theta1 = s[0], theta2 = s[1], dtheta1 = s[2], dtheta2 = s[3];
  const double d1 =
      linkMass1 * linkCom1 * linkCom1 +
      linkMass2 * (linkLength1 * linkLength1 + linkCom2 * linkCom2 +
                   2.0 * linkLength1 * linkCom2 * std::cos(theta2)) +
      2.0 * linkMoi;
  const double d2 = linkMass2 * (linkCom2 * linkCom2 +
                                 linkLength1 * linkCom2 * std::cos(theta2)) +
                    linkMoi;
  const double phi2 =
      linkMass2 * linkCom2 * gravity * std::cos(theta1 + theta2 - pi / 2.0);
  const double phi1 = -linkMass2 * linkLength1 * linkCom2 * dtheta2 * dtheta2 *
                          std::sin(theta2) -
                      2.0 * linkMass2 * linkLength1 * linkCom2 * dtheta2 *
                          dtheta1 * std::sin(theta2) +
                      (linkMass1 * linkCom1 + linkMass2 * linkLength1) *
                          gravity * std::cos(theta1 - pi / 2.0) +
                      phi2;
  const double ddtheta2 =
      (torque + d2 / d1 * phi1 -
       linkMass2 * linkLength1 * linkCom2 * dtheta1 * dtheta1 *
           std::sin(theta2) -
       phi2) /
      (linkMass2 * linkCom2 * linkCom2 + linkMoi - d2 * d2 / d1);
  const double ddtheta1 = -(d2 * ddtheta2 + phi1) / d1;
  return {dtheta1, dtheta2, ddtheta1, ddtheta2};
}

Angles add(const Angles& s, const Angles& d, double h) {
  return {s[0] + h * d[0], s[1] + h * d[1], s[2] + h * d[2], s[3] + h * d[3]};
}

double wrap(double angle) {
  return std::remainder(angle, 2.0 * pi); // to [-pi, pi]
}

Vector observe(const Angles& s) {
  Vector state(6);
  state << std::cos(s[0]), std::sin(s[0]), std::cos(s[1]), std::sin(s[1]),
      s[2] / maxVelocity1, s[3] / maxVelocity2;
  return state;
}

Angles angles(const Vector& state) {
  return {std::atan2(state(1), state(0)), std::atan2(state(3), state(2)),
          state(4) * maxVelocity1, state(5) * maxVelocity2};
}
} // namespace

double Acrobot::tipHeight(const Vector& state) {
  // -cos(theta1) - cos(theta1 + theta2), from the observation.
  const double cos12 = state(0) * state(2) - state(1) * state(3);
  return -state(0) - cos12;
}

Vector Acrobot::reset(Rng& rng) const {
  return observe({uniform(rng, -0.1, 0.1), uniform(rng, -0.1, 0.1),
                  uniform(rng, -0.1, 0.1), uniform(rng, -0.1, 0.1)});
}

Step Acrobot::step(const Vector& state, double action, Rng&) const {
  const double torque = std::clamp(action, -1.0, 1.0);
  const Angles s = angles(state);
  const Angles k1 = derivative(s, torque);
  const Angles k2 = derivative(add(s, k1, dt / 2.0), torque);
  const Angles k3 = derivative(add(s, k2, dt / 2.0), torque);
  const Angles k4 = derivative(add(s, k3, dt), torque);
  Angles next;
  for (std::size_t i = 0; i < 4; ++i)
    next[i] = s[i] + dt / 6.0 * (k1[i] + 2.0 * k2[i] + 2.0 * k3[i] + k4[i]);
  next[0] = wrap(next[0]);
  next[1] = wrap(next[1]);
  next[2] = std::clamp(next[2], -maxVelocity1, maxVelocity1);
  next[3] = std::clamp(next[3], -maxVelocity2, maxVelocity2);
  Step step;
  step.state = observe(next);
  step.terminated = tipHeight(step.state) > 1.0;
  step.reward = step.terminated ? 0.0 : -1.0;
  return step;
}

} // namespace rleval
