#include <algorithm>
#include <cmath>

#include <rleval/worlds/PointMass.h>

namespace rleval {

Vector PointMass::reset(Rng& rng) const {
  Vector state(2);
  state << uniform(rng, -1.0, 1.0), uniform(rng, -0.5, 0.5);
  return state;
}

Step PointMass::step(const Vector& state, double action, Rng&) const {
  const double a = std::clamp(action, -1.0, 1.0);
  const double v = state(1) + dt * a;
  const double x = state(0) + dt * v;
  Step step;
  step.state.resize(2);
  step.state << x, v;
  step.reward = -dt * (x * x + actionCost * a * a);
  // The time step counter is not part of the state, so the remaining-time
  // penalty uses the full horizon: an upper bound, constant per failure.
  if (std::abs(x) > maxPosition) {
    step.terminated = true;
    step.reward -=
        dt * maxPosition * maxPosition * static_cast<double>(maxSteps());
  }
  return step;
}

} // namespace rleval
