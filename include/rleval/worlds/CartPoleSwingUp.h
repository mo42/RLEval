#ifndef RLEVAL_WORLDS_CARTPOLESWINGUP_H_
#define RLEVAL_WORLDS_CARTPOLESWINGUP_H_

#include <rleval/World.h>

namespace rleval {

/**
 * Cart-pole swing-up (as in the DeepMind Control Suite's cartpole/swingup):
 * the pole starts hanging down and has to be swung up and balanced, with the
 * classic cart-pole physics and a continuous force 10 N * clip(a, -1, 1).
 *
 * State: (x / 2.4, xDot / 3, cos theta, sin theta, thetaDot / 10) with
 * theta = 0 upright. Reward per step (1 + cos theta) / 2, i.e. 1 when
 * upright and 0 when hanging; leaving the track (|x| > 2.4) ends the episode.
 * 500 steps of 0.02 s.
 */
class CartPoleSwingUp final : public World {
public:
  std::string name() const override { return "Cart-pole swing-up"; }
  Eigen::Index stateDimension() const override { return 5; }
  std::size_t maxSteps() const override { return 500; }
  Vector reset(Rng& rng) const override;
  Step step(const Vector& state, double action, Rng& rng) const override;
};

} // namespace rleval

#endif // RLEVAL_WORLDS_CARTPOLESWINGUP_H_
