#ifndef RLEVAL_WORLD_H_
#define RLEVAL_WORLD_H_

#include <cstddef>
#include <optional>
#include <string>

#include <rleval/Random.h>

namespace rleval {

/** Result of one environment step. */
struct Step {
  Vector state;
  double reward = 0.0;
  /** The episode ended (success or failure), not just the time limit. */
  bool terminated = false;
};

/**
 * An episodic control task with a vector state and a scalar action.
 *
 * Worlds are stateless: the state is passed in and returned, so one world
 * object can be shared by any number of concurrent episodes.
 */
class World {
public:
  virtual ~World() = default;

  virtual std::string name() const = 0;

  /** Dimension of the state, which is also the policy's feature vector. */
  virtual Eigen::Index stateDimension() const = 0;

  /** Time limit: episodes are truncated after this many steps. */
  virtual std::size_t maxSteps() const = 0;

  /** Sample an initial state. */
  virtual Vector reset(Rng& rng) const = 0;

  /** Apply an action in a state. */
  virtual Step step(const Vector& state, double action, Rng& rng) const = 0;

  /**
   * The best possible return, if known analytically. Used as the reference
   * for score normalisation; otherwise the benchmark searches for the best
   * linear policy.
   */
  virtual std::optional<double> knownBestReturn() const { return {}; }
};

} // namespace rleval

#endif // RLEVAL_WORLD_H_
