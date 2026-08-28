# canvas_ity performance work — benchmarks and correctness tooling

This directory contains the benchmarking and correctness-validation tooling
used to develop and verify the performance improvements in
`src/canvas_ity.hpp`. It is not part of the library itself.

- `microbench.cpp` — isolated microbenchmarks: 17 representative workloads
  (path construction, flattening, fills, strokes, gradients, patterns,
  images, clipping, compositing, shadows, transforms, many small
  primitives, large regions, complex scenes).
- `correctness.cpp` — renders a deterministic corpus of 23 scenes (sizes
  64x64 to 512x512; all paint types; all composite operations; shadows;
  clips; windings; degenerate/offscreen geometry) and writes the raw RGBA8
  output plus FNV-1a64 checksums, so any change in rendered output is
  detected at byte level.
- `base/` — pristine copy of the original `canvas_ity.hpp` used for A/B
  builds.  Not committed; regenerate it from the baseline commit with
  `git show 8be29cb:src/canvas_ity.hpp > bench/base/canvas_ity.hpp`
  (or any other commit to compare against).

## Method

1. Build the harness against `base/` and against `src/`:

       clang++ -O2 -Ibench/base -o /tmp/micro_a bench/microbench.cpp
       clang++ -O2 -Isrc       -o /tmp/micro_b bench/microbench.cpp
       clang++ -O2 -Ibench/base -o /tmp/correct_a bench/correctness.cpp
       clang++ -O2 -Isrc        -o /tmp/correct_b bench/correctness.cpp

2. Correctness: compare raw outputs byte for byte
   (`cmp a.bin b.bin`) and run the official test suite (must stay 76/76).

3. Performance: interleave A/B runs in the same session (background load
   on the benchmark machine varies; interleaving keeps comparisons valid),
   several repetitions, compare best-of times.

4. Profile with `sample <pid>` (macOS) before each change to pick the next
   target, and after to find the next hotspot.

## Results

Machine: Apple M1 (arm64), macOS 26.5, Apple Clang 17, `-O2` release.
Every accepted change produced byte-identical rendered output.

## Official test suite (76 tests, best of 3 per test, geometric mean, interleaved A/B, final verification round)

    baseline 0.650 / 0.643 / 0.645 ms  ->  final 0.387 / 0.390 / 0.393 ms
    (-39.6%)

## Tiger demo (733x757 scene, fresh canvas per trial, best of 64 trials, 3 interleaved runs, final verification round)

    baseline 18.40 / 18.33 / 18.51 ms (avg 18.41)
    final    9.89 / 9.91 / 10.03 ms (avg 9.94)   (-46.0%)

## Microbenchmarks (best of 9 trials, 2 interleaved A/B rounds)

| workload         | baseline |  final | delta  |
|------------------|---------:|-------:|--------|
| path_construction|     2.02 |   2.02 | +0.0%  |
| flattening_fill  |    45.36 |  20.53 | -54.7% |
| fill_small       |    16.89 |  11.21 | -33.6% |
| fill_large       |    61.54 |  17.79 | -71.1% |
| fill_zone_plate  |    26.67 |   9.43 | -64.7% |
| stroke_many      |    63.39 |  28.98 | -54.3% |
| stroke_wide      |   143.78 |  72.16 | -49.8% |
| gradient_linear  |    21.94 |  22.04 | +0.5% (noise) |
| gradient_radial  |    30.11 |  29.72 | -1.3%  |
| pattern_tiled    |   109.77 |  91.18 | -16.9% |
| image_scaled     |   111.66 |  91.68 | -17.9% |
| clip_heavy       |     3.84 |   2.27 | -41.1% |
| composite_ops    |     5.49 |   1.81 | -66.9% |
| shadow_blurred   |    49.07 |  45.15 | -8.0%  |
| transforms       |    12.46 |   4.65 | -62.7% |
| many_primitives  |     5.62 |   0.73 | -87.0% |
| complex_scene    |    48.87 |  29.98 | -38.7% |
| **geo mean**     |  **25.64** | **13.78** | **-46.3%** |

Object code size of the library (`-Os`, `-fno-exceptions`, section gc):
37201 -> 42249 bytes (+13.5%), traded for the speedups above.

## Change record

Each change was made one at a time and validated (byte-identical output
over the corpus plus the official suite) before being kept.

1. **`lines_to_runs`: per-subpath bounding-box fast paths.** Subpaths
   entirely outside the extended canvas are skipped; subpaths entirely
   inside skip the four Sutherland-Hodgman clip passes and the scratch
   copy. Exact by construction: with all sides >= 0 the clipper keeps
   every point unchanged, and the bbox extremes are attained by actual
   points (float addition is monotone). Helps many-small-primitive scenes.

2. **`lines_to_runs`: replace the one global `std::sort` of the pixel runs
   with a counting-sort scatter into per-row buckets plus a sort of each
   row's runs.** Consumers only walk rows in order, so per-row order is
   all that matters. Rows are short and contiguous (cache friendly)
   versus one branchy n-log-n sort over a multi-megabyte run array.
   Tiger 18.4 -> 14.6 ms; suite geo 0.645 -> 0.517 ms.

3. **`render_main`: span-invariant hoisting for solid color paints.** The
   painted color, both mix factors, and `1 - visibility` are constant
   across each span between runs; only the destination pixel varies.
   Evaluation order preserved for bit-exactness. Tiger 14.6 -> 11.2 ms;
   suite geo -> 0.429 ms.

4. **`render_shadow`: hoist the per-pixel paint lookup for solid colors**
   out of the shadow fill loop (the shadow alpha is span-constant), and
   hoist `1 - visibility` in the shadow composite loop. Shadow tests
   -12% geometric mean.

5. **`paint_pixel` pattern sampling**: per-tap integer modulo replaced
   with an incremental wrap counter; bicubic x-weights computed once per
   column instead of once per tapped pixel; `&brush == &image_brush`
   hoisted. The first attempt kept the code inline in `paint_pixel` and
   *regressed gradients by 12%* (cross-branch codegen coupling); moving
   the sampling into its own function (`paint_pattern`) restored
   gradients to baseline-or-better and kept the pattern/image wins
   (-12% to -18%).

6. **`set_pattern`: 256-entry linearization table.** All 256 possible
   byte channel values are linearized once per call (bit-identical by
   construction) instead of calling powf-based linearization per pixel
   channel. Neutral on the suite's small images; large images convert
   several times faster.

7. **`render_shadow`: box-blur loop splitting.** Each box-blur walk is
   split into head/middle/tail sections so the middle runs without bounds
   branches. Shadow blur tests approx. -9%.

8. **Small exact cleanups.** `add_tessellation` skips the stroke-only
   cosine/length computations when filling; `add_half_stroke` computes
   the edge length once instead of twice (two `sqrtf` -> one);
   `render_main` hoists `coverage * global_alpha` per span for non-solid
   paints. Tiger 11.2 -> 10.9 ms.

9. **`render_main`: default-clip fast path.** When no clip region has been
   set, the mask is just two synthetic events per row with full
   visibility; the runs are walked directly and each row is finished out
   to the canvas edge instead of merging against the mask. Span blending
   is factored into `draw_span`, shared by both paths (visibility = 1.0
   feeds the identical expressions, so output is bit-identical).
   many_primitives -80%, fill_small -27%, tiger -7%.

10. **`lines_to_runs`: counting sort by column for long rows** (>= 64
    runs), with a small insertion pass ordering same-pixel runs by
    |delta| (matching the comparator's order). Short rows keep
    `std::sort`. stroke_wide -39%, stroke_many -40%, flattening_fill
    -43%, complex_scene -23%.

## Rejected experiments (measured, then reverted or not pursued)

- *Fusing the coalesce pass into the per-row sort loop*: no measurable
  gain (slightly worse); reverted to keep the code simpler.
- *Inline pattern restructure* (see 5): gradient regression; replaced by
  the `paint_pattern` split.
- *Shadow-blur ping-pong buffers* to remove 2 of 3 row copies: small
  estimated win for added complexity and memory; not pursued.
- *Incremental per-pixel updates* (inverse-transform stepping, slope
  accumulation in `add_runs`, precomputed `1/span`, regrouped
  `coverage*global_alpha*color` products): all reduce float operations
  but reassociate floating-point arithmetic, changing output bits;
  rejected to preserve rendering exactly.
- *Lookup tables for `delinearized()` in `get_image_data`*: the input is
  a continuous float, not one of 256 byte values; no exact table exists.
- *Caching converted pattern images across `draw_image` calls*: would
  retain external pointers and risk stale data if the caller mutates the
  image; contrary to the library's design.
- *Separable two-pass bicubic resampling*: algorithmically appealing but
  reassociates the filter sums (not bit-exact). Future work if byte-level
  identity is ever relaxed.
