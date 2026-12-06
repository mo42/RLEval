#ifndef RLEVAL_ALGORITHM_H_
#define RLEVAL_ALGORITHM_H_

#include <cstddef>
#include <string>

#include <rleval/World.h>

namespace rleval {

/**
 * A policy search method for linear policies a = theta^T s.
 *
 * The algorithm owns its parameters (and any further search state, such as
 * a search distribution). The benchmark evaluates parameters() after every
 * update with the deterministic policy.
 */
class Algorithm {
public:
  virtual ~Algorithm() = default;

  virtual std::string name() const = 0;

  /** Current policy parameters theta. */
  virtual const Vector& parameters() const = 0;

  /**
   * Perform one update from fresh rollouts.
   *
   * return: the number of training episodes used, so that methods can be
   * compared at equal sample cost
   */
  virtual std::size_t update(const World& world, Rng& rng) = 0;
};

} // namespace rleval

#endif // RLEVAL_ALGORITHM_H_
