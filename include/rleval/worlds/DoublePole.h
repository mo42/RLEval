#ifndef RLEVAL_WORLDS_DOUBLEPOLE_H_
#define RLEVAL_WORLDS_DOUBLEPOLE_H_

#include <rleval/World.h>

namespace rleval {

/**
 * Double pole balancing (Wieland 1991) as used in the neuroevolution
 * literature (e.g. Gomez & Miikkulainen's ESP, Stanley's NEAT): two poles of
 * 1 m and 0.1 m on one cart, with full state information.
 *
 * State: (x, xDot, theta1, theta1Dot, theta2, theta2Dot). The action is the
 * force F = 10 N * clip(a, -1, 1). Integration with RK4 at 0.01 s, two steps
 * per action. Reward +1 per step; the episode ends when a pole tilts more
 * than 36 degrees or the cart leaves the track. The long pole starts at 4.5
 * degrees. Return range: [1, 1000].
 */
class DoublePole final : public World {
public:
  std::string name() const override { return "Double pole"; }
  Eigen::Index stateDimension() const override { return 6; }
  std::size_t maxSteps() const override { return 1000; }
  Vector reset(Rng& rng) const override;
  Step step(const Vector& state, double action, Rng& rng) const override;
  std::optional<double> knownBestReturn() const override {
    return static_cast<double>(maxSteps());
  }

  static bool failed(const Vector& state);
  /** Time derivative of the state under a force (exposed for tests). */
  static Vector derivative(const Vector& state, double force);
};

} // namespace rleval

#endif // RLEVAL_WORLDS_DOUBLEPOLE_H_
