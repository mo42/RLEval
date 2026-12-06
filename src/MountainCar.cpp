#include <algorithm>
#include <cmath>

#include <rleval/worlds/MountainCar.h>

namespace rleval {

Vector MountainCar::reset(Rng& rng) const {
  Vector state(2);
  state << uniform(rng, -0.6, -0.4), 0.0;
  return state;
}

Step MountainCar::step(const Vector& state, double action, Rng&) const {
  const double force = std::clamp(action, -1.0, 1.0);
  const double position = state(0);
  double velocity = state(1) * maxVelocity;
  velocity += 0.001 * force - 0.0025 * std::cos(3.0 * position);
  velocity = std::clamp(velocity, -maxVelocity, maxVelocity);
  double nextPosition = position + velocity;
  if (nextPosition < minPosition) {
    // Inelastic collision with the left wall.
    nextPosition = minPosition;
    velocity = 0.0;
  }
  Step step;
  step.state.resize(2);
  step.state << nextPosition, velocity / maxVelocity;
  step.reward = -1.0;
  step.terminated = nextPosition >= goalPosition;
  return step;
}

} // namespace rleval
