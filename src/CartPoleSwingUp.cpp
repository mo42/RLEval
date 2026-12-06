#include <algorithm>
#include <cmath>
#include <numbers>

#include <rleval/worlds/CartPoleSwingUp.h>

namespace rleval {

namespace {
constexpr double gravity = 9.8;
constexpr double cartMass = 1.0;
constexpr double poleMass = 0.1;
constexpr double totalMass = cartMass + poleMass;
constexpr double halfLength = 0.5;
constexpr double poleMassLength = poleMass * halfLength;
constexpr double forceMagnitude = 10.0;
constexpr double timeStep = 0.02;
constexpr double maxPosition = 2.4;
constexpr double velocityScale = 3.0;
constexpr double angularScale = 10.0;

Vector observe(double x, double xDot, double theta, double thetaDot) {
  Vector state(5);
  state << x / maxPosition, xDot / velocityScale, std::cos(theta),
      std::sin(theta), thetaDot / angularScale;
  return state;
}
} // namespace

Vector CartPoleSwingUp::reset(Rng& rng) const {
  return observe(uniform(rng, -0.05, 0.05), uniform(rng, -0.05, 0.05),
                 std::numbers::pi + uniform(rng, -0.05, 0.05),
                 uniform(rng, -0.05, 0.05));
}

Step CartPoleSwingUp::step(const Vector& state, double action, Rng&) const {
  const double x = state(0) * maxPosition;
  const double xDot = state(1) * velocityScale;
  const double theta = std::atan2(state(3), state(2));
  const double thetaDot = state(4) * angularScale;
  const double force = forceMagnitude * std::clamp(action, -1.0, 1.0);
  const double cosTheta = std::cos(theta);
  const double sinTheta = std::sin(theta);
  const double temp =
      (force + poleMassLength * thetaDot * thetaDot * sinTheta) / totalMass;
  const double thetaAcc =
      (gravity * sinTheta - cosTheta * temp) /
      (halfLength * (4.0 / 3.0 - poleMass * cosTheta * cosTheta / totalMass));
  const double xAcc = temp - poleMassLength * thetaAcc * cosTheta / totalMass;
  // Semi-implicit Euler: more stable than explicit Euler for a spinning pole.
  const double nextXDot = xDot + timeStep * xAcc;
  const double nextThetaDot = thetaDot + timeStep * thetaAcc;
  const double nextX = x + timeStep * nextXDot;
  const double nextTheta = theta + timeStep * nextThetaDot;
  Step step;
  step.state = observe(nextX, nextXDot, nextTheta, nextThetaDot);
  step.terminated = std::abs(nextX) > maxPosition;
  step.reward = step.terminated ? 0.0 : (1.0 + std::cos(nextTheta)) / 2.0;
  return step;
}

} // namespace rleval
