#ifndef RLEVAL_RANDOM_H_
#define RLEVAL_RANDOM_H_

#include <cstdint>
#include <random>

#include <Eigen/Core>

namespace rleval {

/**
 * Random number generator. Every function that needs randomness takes one
 * explicitly, so runs are reproducible from their seed and independent runs
 * can execute in parallel.
 */
using Rng = std::mt19937_64;

using Vector = Eigen::VectorXd;

/** Standard normal sample. */
inline double normal(Rng& rng) {
  return std::normal_distribution<double>(0.0, 1.0)(rng);
}

/** Uniform sample from [low, high). */
inline double uniform(Rng& rng, double low, double high) {
  return std::uniform_real_distribution<double>(low, high)(rng);
}

/** Vector of independent standard normal samples. */
inline Vector normalVector(Eigen::Index size, Rng& rng) {
  Vector v(size);
  for (Eigen::Index i = 0; i < size; ++i)
    v(i) = normal(rng);
  return v;
}

/**
 * Derive a seed for an independent stream from a base seed and a stream id
 * (SplitMix64 finaliser), e.g. separate training and evaluation streams.
 */
inline std::uint64_t deriveSeed(std::uint64_t seed, std::uint64_t stream) {
  std::uint64_t z = seed + 0x9E3779B97F4A7C15ULL * (stream + 1);
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31);
}

} // namespace rleval

#endif // RLEVAL_RANDOM_H_
