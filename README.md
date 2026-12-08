# RLEval
[![CI](https://github.com/mo42/RLEval/actions/workflows/ci.yml/badge.svg)](https://github.com/mo42/RLEval/actions/workflows/ci.yml)

RLEval is a small C++20 framework for **learning about policy search and how
to evaluate it**: four classic algorithms, five familiar control tasks and
an evaluation protocol that reports uncertainty instead of single lucky
runs. The code is meant to be read: every algorithm and task fits on a page
or two, and Eigen is the only dependency.

It started in 2016 as a playground next to a reinforcement learning course.
It covers two things:

1. **Policy search for policies linear in their parameters**, `a = θᵀφ(s)`:
   finite differences, REINFORCE, PoWER and the cross-entropy method, each
   about a page of code with Eigen as the only dependency. φ is the state
   itself or, for tasks that need a nonlinear controller, the state plus
   random Fourier features.
2. **Rigorous comparison**: equal tuning budgets, separate tuning and
   evaluation seeds, common random numbers and the statistics recommended by
   Agarwal et al. (2021), "Deep Reinforcement Learning at the Edge of the
   Statistical Precipice": interquartile mean, stratified bootstrap
   confidence intervals, performance profiles and probability of improvement.

## Results
With the default settings (20 seeds, 100 updates of 20 rollouts each), no
method leads on every task: PoWER does best overall, but REINFORCE and the
cross-entropy method clearly beat it on the pendulum.

| Final score, IQM [95% CI] | Pendulum | Acrobot | Cart-pole swing-up | Mountain car | Double pole |
|---|---|---|---|---|---|
| Finite differences | 0.31 [0.21, 0.40] | 0.96 [0.94, 0.97] | 0.54 [0.52, 0.56] | 1.00 [1.00, 1.01] | 0.71 [0.35, 0.99] |
| REINFORCE | 0.93 [0.63, 1.17] | 0.93 [0.75, 0.97] | 0.59 [0.57, 0.62] | 0.68 [0.33, 0.91] | 0.02 [0.02, 0.04] |
| PoWER | 0.17 [0.06, 0.36] | 1.01 [1.00, 1.02] | 0.68 [0.61, 0.75] | 1.00 [0.99, 1.01] | 1.00 [0.63, 1.00] |
| Cross-entropy | 0.75 [0.52, 0.96] | 0.88 [0.84, 0.91] | 0.70 [0.66, 0.72] | 0.96 [0.95, 0.96] | 0.40 [0.10, 0.78] |

Scores are normalised per task: 0 is the do-nothing policy θ = 0, 1 is the
maximum return (double pole) or the best policy of the same form found by a
long cross-entropy search, re-evaluated on fresh episodes; a trained run
that beats the search scores above 1. The results page shows learning
curves, per-seed results, animations of trained policies and the tuning
grids.

## Quickstart
```cpp
#include <rleval/Rollout.h>
#include <rleval/algorithms/Power.h>
#include <rleval/worlds/Acrobot.h>

rleval::Acrobot world;
rleval::Rng rng(42);
rleval::Power power(world.stateDimension()); // policy a = θᵀs, θ = 0
for (int i = 0; i < 50; ++i)
  power.update(world, rng); // 20 rollouts per update
double score = rleval::evaluate(world, power.parameters(), 20, rng);
```

[`examples/Quickstart.cpp`](examples/Quickstart.cpp) runs this and also
defines a world of its own in 25 lines. Build it with the project and run
`build/Quickstart`.

## Building
Requirements: a C++20 compiler (GCC or Clang) and CMake 3.18 or newer.
[Eigen](https://eigen.tuxfamily.org) 3.3 or newer is used if installed;
otherwise CMake downloads Eigen 3.4.0 while configuring.

```sh
git clone https://github.com/mo42/RLEval.git && cd RLEval
cmake -S . -B build
cmake --build build
ctest --test-dir build
```

Pass `-DRLEVAL_WERROR=ON` to treat compiler warnings as errors.

## Running the benchmark
```sh
build/rleval --out site/results.json   # about 7 minutes on 8 cores
python3 site/build.py                  # writes the static page to site/dist/
```

`rleval` first tunes every algorithm over 15 hyperparameter settings on
separate seeds, then evaluates the best setting on fresh seeds, prints a
summary and writes every result as JSON. Options: `--seeds`, `--updates`,
`--eval-episodes`, `--tuning-seeds`, `--threads`, `--bootstrap`, `--out` and
`--quick` for a fast smoke run (about 20 s). Results are deterministic for a
given configuration, independent of the number of threads.

## Results page
`site/build.py` turns `results.json` into a static page with learning
curves, per-seed results, animations of trained policies and the tuning
grids; every claim on it is computed from the data. Open
`site/dist/index.html` directly in a browser, or serve the folder:

```sh
python3 -m http.server -d site/dist 8000   # http://localhost:8000
```

To publish it, upload the contents of `site/dist/` to any static host; the
page uses relative paths and makes no requests to other servers. The page
is generated, so `site/dist/` is not under version control.

## Library
```
include/rleval/
  World.h, Rollout.h, Algorithm.h, Random.h   interfaces and helpers
  algorithms/   FiniteDifference, Reinforce, Power, CrossEntropy
  worlds/       Pendulum, Acrobot, CartPoleSwingUp, MountainCar,
                DoublePole, FourierFeatures (benchmark tasks);
                CartPole, PointMass (quick checks in the unit tests)
  Benchmark.h   parallel runs, reference returns, normalisation
  Statistics.h  IQM, bootstrap intervals, profiles, P(improvement)
apps/rleval.cpp the benchmark
examples/       a quickstart, including a world of your own
tests/          unit tests (ctest)
site/           results page: template.html, style.css, app.js, fonts/
                and build.py, which writes the deployable site/dist/
```

A world is stateless (`reset` and `step` take and return the state), so one
world object serves any number of parallel episodes. Every random number
comes from an explicitly passed generator.

Adding an algorithm means implementing `Algorithm::update`, which performs
one update from fresh rollouts and returns the number of training episodes
it used, so methods are compared at equal sample cost.

### Algorithms
- **Finite differences**: regress return changes on random parameter
  perturbations (Peters & Schaal 2008).
- **REINFORCE**: episodic likelihood-ratio gradient with the
  variance-minimising baseline (Williams 1992; Peters & Schaal 2008).
- **PoWER**: return-weighted average of parameter explorations with
  importance sampling of the best rollouts (Kober & Peters 2009).
- **Cross-entropy**: noisy cross-entropy method with a diagonal Gaussian
  (Szita & Lőrincz 2006).

### Worlds
The benchmark uses five familiar control tasks:

- **Pendulum**: swing up and hold a pendulum whose motor is too weak to lift
  it directly; Gymnasium's Pendulum-v1.
- **Acrobot**: swing the tip of a two-link arm, motor at the elbow only,
  above a bar (Sutton 1996); Gymnasium's Acrobot-v1 with a continuous torque.
- **Cart-pole swing-up**: swing the pole up from hanging and balance it, as
  in the DeepMind Control Suite.
- **Mountain car**: rock an underpowered car out of a valley; continuous
  force, −1 per step until the top.
- **Double pole**: balance poles of 1 m and 0.1 m on one cart
  (Wieland 1991).

The two swing-ups need a nonlinear controller, so their policies see 128
random Fourier features of the state as well (`FourierFeatures`, after
Rajeswaran et al. 2017); the algorithms stay unchanged. Cart pole and point
mass are still in the library as fast checks for the unit tests.
