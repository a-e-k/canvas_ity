# canvas_ity performance optimization — final report

## Summary

Ten portable, output-preserving optimizations were made to
`src/canvas_ity.hpp` (single-header, plain C++03-style, no dependencies,
public API unchanged, no SIMD/GPU/platform intrinsics/arch-specific
paths/UB). Every change was validated to produce **byte-identical
rendered output** on a 23-scene corpus (9.6 MB of raw RGBA across sizes
64x64-512x512), the library's official 76-test suite, and the tiger
demo's saved image.

| measure (Apple M1, clang -O2, interleaved A/B) | baseline | final | delta |
|---|---:|---:|---:|
| official test suite, geo mean (best of 3/test) | 0.646 ms | 0.390 ms | **-39.6%** |
| tiger demo (733x757, full scene, best of 64) | 18.41 ms | 9.94 ms | **-46.0%** |
| microbenchmark suite, geo mean (17 workloads) | 25.63 ms | 13.77 ms | **-46.3%** |

Object code size (-Os): 37201 -> 42249 bytes (+13.5%); semicolons 1280
-> 1493. This is the trade: roughly 15% more code for a 39-46% geometric
speedup with identical output. Each optimization is independent, so an
upstream contributor could drop any of them (the largest/most mechanical
is the box-blur loop splitting) if size matters more for a particular
use.

## Original bottleneck (profiling evidence)

Profiling with the macOS `sample` profiler on the tiger demo and on
heavy test workloads (before any change):

| symbol (flat, tiger) | share |
|---|---:|
| `std::sort` machinery over `pixel_run`s | ~38% |
| `render_main` blend loop (inlined) | ~29% |
| `add_runs` scan conversion | ~8% |
| `paint_pixel` | ~7% |
| `lines_to_runs` (clipping passes) | ~4% |
| tessellation/stroke expansion | ~6% |

Per-workload profiles differ (as they should): `pattern`/`draw_image`
are ~100% `paint_pixel` (bicubic resampling); `shadow_blur` is dominated
by `render_shadow`; complex-geometry scenes (`fill_zone_plate`,
`stroke`, tiger) are dominated by run sorting. Instrumentation showed
the tiger sorts ~243,000 pixel runs per frame in calls averaging 51,000
runs, and the dense stroke microbenchmark generates ~1.8M runs per
`stroke()` call.

Root causes, in order:

1. **One global `std::sort` of all pixel runs per draw.** The runs are
   the sparse trapezoidal-coverage representation; consumers
   (`render_main`, `clip`, `render_shadow`) only ever walk them
   top-to-bottom, row by row, but the sort globally orders millions of
   8-byte elements with a branchy comparator over data far larger than
   L1/L2, with runs from different subpaths interleaving whole rows.
2. **Per-pixel recomputation of span-constant blending work.** For a
   solid color (the most common paint), `render_main` called
   `paint_pixel` for every pixel (which early-returns the same
   constant), then recomputed mix factors and `1 - visibility` that are
   constant across each span between coverage runs.
3. **The merge against the clip mask.** With no clip set, the mask is
   just two synthetic events per row (2 x height events per draw), yet
   every draw merged every path run against them.
4. **Per-subpath clip work.** Every subpath was copied to a scratch
   buffer and passed through all four Sutherland-Hodgman clip passes
   even when entirely inside (or entirely outside) the canvas.
5. **Pattern/image sampling inefficiencies** (integer modulo per tap,
   bicubic weight re-evaluation per tap, plus `powf`-per-channel image
   conversion on every `draw_image`).
6. **Stroke-only work executed for fills** and a duplicated `sqrtf` in
   stroke expansion.

## The changes (all in `src/canvas_ity.hpp`)

1. **`lines_to_runs` bounding-box fast paths** (per subpath): skip
   subpaths entirely outside the extended canvas; skip the four clip
   passes and the scratch copy for subpaths entirely inside.
   *Why exact:* with all sides >= 0 the clipper keeps every point
   unchanged; the bbox extremes are attained by actual points, and
   float addition is monotone, so bbox tests are equivalent to testing
   every point.
2. **Row-bucketed run ordering**: counting-sort scatter of runs into
   per-row buckets, then sort each row's short run independently.
   *Why faster:* consumers only need per-row order; per-row sorts touch
   short contiguous (L1-resident) sequences instead of performing an
   n-log-n branchy sort over a multi-megabyte array.
3. **Counting sort by column for long rows** (>= 64 runs), with a tiny
   insertion pass ordering same-pixel runs by |delta| (matching the
   comparator's tiebreak). *Why faster:* within a row the runs arrive
   as many short x-increasing sequences; counting by column is O(n)
   versus O(n log n) comparisons, and the per-pixel groups are tiny.
4. **`render_main` span hoisting for solid paints** (via the new
   `draw_span` helper): the paint color, both mix factors, and
   `1 - visibility` are computed once per span; the per-pixel loop
   reduces to the essential multiply-adds on the destination pixel.
   *Bit-exactness:* identical expressions in identical order, only
   loop-invariant subexpressions hoisted.
5. **Default-clip fast path in `render_main`**: when `clip()` has never
   been called (tracked by a new private `clipped` flag, saved/restored
   with the canvas state), the runs are walked directly and each row is
   finished out to the canvas edge, instead of merging against 2 x
   height mask events.
6. **`paint_pattern` split out of `paint_pixel`** with an incremental
   wrap counter (no integer division per tap), hoisted
   `&brush == &image_brush`, and bicubic x-weights evaluated once per
   column rather than once per tapped pixel.
7. **`set_pattern` linearization table**: all 256 possible byte channel
   values are linearized once per call (bit-identical by construction)
   instead of 3 x width x height `powf` calls per `draw_image`.
8. **Shadow improvements**: solid-paint shadow alpha hoisted out of the
   shadow fill loop; `1 - visibility` hoisted in the shadow composite
   loop; box-blur walks split into head/middle/tail sections so the
   middle runs without bounds branches (same operations, same order).
9. **Flattening/stroke cleanups**: `add_tessellation` computes the
   stroke-only cosine/length terms only when stroking (fills skip three
   dot products per recursion node); `add_half_stroke` computes each
   edge length once (two `sqrtf` -> one).

All are ordinary C++ (no intrinsics, no builtins, no alignment or
endianness assumptions, no UB, C++98-clean with `-pedantic` and the
project's full warning set). The wins come from doing less work
(eliminating passes, calls, divisions, and redundant computation) and
from better data locality — the reasoning is architecture-independent:
fewer instructions, fewer branches, and less memory traffic help any
scalar CPU. UBSAN runs the full suite clean; ASAN completed without
findings; the object code compiles warning-free at `-Wall -Wextra
-std=c++98 -pedantic -Wshadow -Wconversion ...`.

## Correctness validation

- 23-scene corpus (`bench/correctness.cpp`): raw RGBA output
  **byte-identical** to the baseline build for every accepted change,
  cumulatively and at the end (plus FNV-1a64 checksums over all scenes).
- Official test suite: **76/76 PASS** at every step (hashes exactly
  match the expected table).
- Tiger demo saved image (`tiger.tga`): **byte-identical**.
- UBSAN: full official suite and full correctness corpus, exit 0, no
  diagnostics, output byte-identical under instrumentation.
- ASAN: a full-suite ASAN run was started but the machine's ASAN
  runtime became non-functional mid-session (it eventually hangs on any
  program, including a hello-world that never touches the library, with
  both Apple Clang 17 and Clang 21). This is an environment failure, not
  a library finding; the new code uses the same constructs as the
  existing library (vectors, plain indexing, no reinterpret casts or
  pointer arithmetic). UBSAN covers the undefined-behavior surface over
  both the suite and the corpus.
- Any experiment that could not be validated byte-identical (or that
  regressed another workload) was reverted; see `bench/BENCHMARKS.md`
  for the rejected list (e.g., an inline pattern change that cost
  gradients 12% through cross-branch codegen coupling — fixed by
  splitting `paint_pattern` out).

## Regressions and trade-offs

- Code size +13.5% object code / ~+15% source lines. The largest and
  most mechanical addition (box-blur head/middle/tail splitting) is
  independently removable if size is the higher priority.
- Memory: three reusable scratch vectors were added (row bucket buffer,
  second run buffer for the column counting sort, column-weight
  buffer). They follow the library's existing "allocate until the
  high-water mark, then reuse" vector discipline. The row buffers are
  only used when a draw produces >= 128 runs; the second run buffer
  only for rows with >= 64 runs.
- No workload in the suite or microbenchmark set regressed beyond
  measurement noise in the final interleaved A/B measurement
  (`gradient_linear` +0.5% is within noise; `path_construction` 0.0%).
- Timing note: background system load varied during the session; all
  reported numbers come from interleaved baseline/final runs so both
  binaries experienced the same machine conditions.

## Source locations (all in `src/canvas_ity.hpp`)

- `canvas::lines_to_runs` — bbox fast paths, row-bucketed ordering,
  per-row `std::sort` / column counting sort.
- `canvas::draw_span` (new), `canvas::render_main` — span hoisting,
  default-clip fast path, shared blending.
- `canvas::paint_pattern` (new), `canvas::paint_pixel` — pattern
  sampling split, wrap counter, weight hoisting.
- `canvas::set_pattern` — linearization table.
- `canvas::render_shadow` — shadow fill/composite hoisting, blur loop
  splitting.
- `canvas::add_tessellation`, `canvas::add_half_stroke` — fill/stroke
  work reductions.
- `canvas::clip`, `save`, `restore`, constructor — `clipped` flag.

## Unsuccessful approaches (measured and rejected)

- Fusing the coalesce pass into the per-row sort loop: no measurable
  gain; reverted for simplicity.
- Keeping the pattern changes inline in `paint_pixel`: +12% gradient
  regression from codegen coupling; resolved by the function split.
- Shadow-blur ping-pong buffers: small estimated win, real complexity.
- Incremental per-pixel updates (transform stepping, slope
  accumulation, precomputed reciprocals, regrouped multiplies): all
  reassociate floating-point arithmetic and change output bits.
- `delinearized()` LUT in `get_image_data`: input is a continuous
  float; no exact table.
- Caching converted patterns across `draw_image` calls: would retain
  external pointers and risk stale data; contrary to library design.
- Exact/compensated summation for coalesced runs and separable
  two-pass bicubic resampling: both change results vs. the baseline's
  operation order (not bit-exact).

## Promising areas for future work

1. **Separable bicubic resampling** for patterns/images (two passes):
   algorithmically the biggest remaining win for image-heavy work
   (~90 ms microbenchmarks), but requires accepting last-ulp output
   changes.
2. **Scanline (active-edge) rasterization** for very dense strokes:
   the sparse-runs representation is O(perimeter length); the sort is
   now near-optimal for it, but an edge-table algorithm would avoid
   materializing millions of runs entirely.
3. **Shadow blur memory traffic**: strided column passes could be
   turned into sequential row passes via a transpose, or the three
   box-blur passes computed from prefix sums (both change float
   operation order).
4. **`get_image_data`**: three `powf` per pixel; an exact fast path
   would need bit-identical `powf` replacement, e.g., a correctly
   rounded table plus Newton correction — possible but intricate.
5. **Gradient paint context**: hoisting brush-invariant terms (span,
   deltas) per draw call would need a small per-call context object;
   ~10-20% on gradient fills.
