#ifndef RLEVAL_WORLDS_MOUNTAINCAR_H_
#define RLEVAL_WORLDS_MOUNTAINCAR_H_

#include <rleval/World.h>

namespace rleval {

/**
 * Mountain car (Moore 1990; Sutton & Barto) with a continuous engine force
 * a in [-1, 1]. The car is too weak to drive up directly and has to build up
 * momentum.
 *
 * State: (position, velocity / maxVelocity), i.e. the velocity is scaled to
 * [-1, 1] so that both features have a similar scale.
 *
 * Reward -1 per step until the car reaches position 0.5. Return range:
 * [-1000, about -100]. The reward is sparse: a policy only learns something
 * once its exploration reaches the goal.
 */
class MountainCar final : public World {
public:
  static constexpr double maxVelocity = 0.07;
  static constexpr double minPosition = -1.2;
  static constexpr double goalPosition = 0.5;

  std::string name() const override { return "Mountain car"; }
  Eigen::Index stateDimension() const override { return 2; }
  std::size_t maxSteps() const override { return 1000; }
  Vector reset(Rng& rng) const override;
  Step step(const Vector& state, double action, Rng& rng) const override;
};

} // namespace rleval

#endif // RLEVAL_WORLDS_MOUNTAINCAR_H_
