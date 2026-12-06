#ifndef RLEVAL_WORLDS_CARTPOLE_H_
#define RLEVAL_WORLDS_CARTPOLE_H_

#include <rleval/World.h>

namespace rleval {

/**
 * Cart-pole balancing (Barto, Sutton & Anderson 1983) with the classic
 * constants. State: (x, xDot, theta, thetaDot). A positive action pushes the
 * cart right, a non-positive one left (bang-bang force of 10 N). Small
 * Gaussian process noise acts on position and angle.
 *
 * Reward +1 per step; the episode ends when the pole tilts more than 12
 * degrees or the cart leaves the track. Return range: [1, 1000].
 */
class CartPole final : public World {
public:
  std::string name() const override { return "Cart pole"; }
  Eigen::Index stateDimension() const override { return 4; }
  std::size_t maxSteps() const override { return 1000; }
  Vector reset(Rng& rng) const override;
  Step step(const Vector& state, double action, Rng& rng) const override;
  std::optional<double> knownBestReturn() const override {
    return static_cast<double>(maxSteps());
  }

  static bool failed(const Vector& state);
};

} // namespace rleval

#endif // RLEVAL_WORLDS_CARTPOLE_H_
