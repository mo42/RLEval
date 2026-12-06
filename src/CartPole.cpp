#include <cmath>

#include <rleval/worlds/CartPole.h>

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
constexpr double processNoise = 0.01;
constexpr double maxAngle = 12.0 * 3.14159265358979323846 / 180.0;
constexpr double maxPosition = 2.4;
} // namespace

bool CartPole::failed(const Vector& state) {
  return std::abs(state(0)) > maxPosition || std::abs(state(2)) > maxAngle;
}

Vector CartPole::reset(Rng& rng) const {
  Vector state(4);
  for (Eigen::Index i = 0; i < 4; ++i)
    state(i) = uniform(rng, -0.05, 0.05);
  return state;
}

Step CartPole::step(const Vector& state, double action, Rng& rng) const {
  const double xDot = state(1);
  const double theta = state(2);
  const double thetaDot = state(3);
  const double force = action > 0.0 ? forceMagnitude : -forceMagnitude;
  const double cosTheta = std::cos(theta);
  const double sinTheta = std::sin(theta);
  const double temp =
      (force + poleMassLength * thetaDot * thetaDot * sinTheta) / totalMass;
  const double thetaAcc =
      (gravity * sinTheta - cosTheta * temp) /
      (halfLength * (4.0 / 3.0 - poleMass * cosTheta * cosTheta / totalMass));
  const double xAcc = temp - poleMassLength * thetaAcc * cosTheta / totalMass;

  Step step;
  step.state.resize(4);
  step.state(0) = state(0) + timeStep * xDot + processNoise * normal(rng);
  step.state(1) = xDot + timeStep * xAcc;
  step.state(2) = theta + timeStep * thetaDot + processNoise * normal(rng);
  step.state(3) = thetaDot + timeStep * thetaAcc;
  step.terminated = failed(step.state);
  step.reward = 1.0;
  return step;
}

} // namespace rleval
