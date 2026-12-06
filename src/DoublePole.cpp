#include <algorithm>
#include <cmath>

#include <rleval/worlds/DoublePole.h>

namespace rleval {

namespace {
constexpr double gravity = 9.8;
constexpr double cartMass = 1.0;
constexpr double poleMass[2] = {0.1, 0.01};
constexpr double halfLength[2] = {0.5, 0.05};
constexpr double poleFriction = 0.000002;
constexpr double forceMagnitude = 10.0;
constexpr double timeStep = 0.01;
constexpr double pi = 3.14159265358979323846;
constexpr double maxAngle = 36.0 * pi / 180.0;
constexpr double maxPosition = 2.4;
constexpr double initialAngle = 4.5 * pi / 180.0;

Vector rk4(const Vector& state, double force) {
  const Vector k1 = DoublePole::derivative(state, force);
  const Vector k2 = DoublePole::derivative(state + 0.5 * timeStep * k1, force);
  const Vector k3 = DoublePole::derivative(state + 0.5 * timeStep * k2, force);
  const Vector k4 = DoublePole::derivative(state + timeStep * k3, force);
  return state + (timeStep / 6.0) * (k1 + 2.0 * k2 + 2.0 * k3 + k4);
}
} // namespace

Vector DoublePole::derivative(const Vector& s, double force) {
  // Effective force and mass of each pole on the cart (Wieland 1991);
  // angles are measured from upright, positive gravity pulls them down.
  double effectiveForce = 0.0;
  double effectiveMass = 0.0;
  for (int i = 0; i < 2; ++i) {
    const double theta = s(2 + 2 * i);
    const double thetaDot = s(3 + 2 * i);
    const double ml = poleMass[i] * halfLength[i];
    effectiveForce +=
        ml * thetaDot * thetaDot * std::sin(theta) +
        0.75 * poleMass[i] * std::cos(theta) *
            (poleFriction * thetaDot / ml - gravity * std::sin(theta));
    effectiveMass +=
        poleMass[i] * (1.0 - 0.75 * std::cos(theta) * std::cos(theta));
  }
  const double xAcc = (force + effectiveForce) / (cartMass + effectiveMass);
  Vector d(6);
  d(0) = s(1);
  d(1) = xAcc;
  for (int i = 0; i < 2; ++i) {
    const double theta = s(2 + 2 * i);
    const double thetaDot = s(3 + 2 * i);
    const double ml = poleMass[i] * halfLength[i];
    d(2 + 2 * i) = thetaDot;
    d(3 + 2 * i) = -0.75 / halfLength[i] *
                   (xAcc * std::cos(theta) - gravity * std::sin(theta) +
                    poleFriction * thetaDot / ml);
  }
  return d;
}

bool DoublePole::failed(const Vector& s) {
  return std::abs(s(0)) > maxPosition || std::abs(s(2)) > maxAngle ||
         std::abs(s(4)) > maxAngle;
}

Vector DoublePole::reset(Rng&) const {
  Vector state = Vector::Zero(6);
  state(2) = initialAngle;
  return state;
}

Step DoublePole::step(const Vector& state, double action, Rng&) const {
  const double force = forceMagnitude * std::clamp(action, -1.0, 1.0);
  Step step;
  step.state = rk4(rk4(state, force), force);
  step.reward = 1.0;
  step.terminated = failed(step.state);
  return step;
}

} // namespace rleval
