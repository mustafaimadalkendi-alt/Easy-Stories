# Umfeld Test Suite

This directory contains unit and integration tests for the Umfeld library.

## Running Tests

```bash
cmake -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

For headless CI environments:

```bash
SDL_VIDEODRIVER=offscreen ctest --test-dir build
```

## Test Structure

```
tests/
├── TestHarness.h          # Custom test framework (no external deps)
├── tests_main.cpp         # Test entry point
├── mocks/                # Mock classes for dependency injection
│   ├── MockFileSystem.h
│   ├── MockClock.h
│   └── MockRandom.h
├── fixtures/
│   ├── fixtures.h         # Shared test fixtures
│   └── test_data.cpp     # Test data constants
├── unit/                 # Unit tests (pure logic, no I/O)
│   ├── test_math.cpp
│   ├── test_color.cpp
│   ├── test_noise.cpp
│   ├── test_audio_buffer.cpp
│   ├── test_vertex.cpp
│   ├── test_triangulator.cpp
│   ├── test_ushape.cpp
│   └── test_frame_statistics.cpp
└── integration/          # Integration tests (subsystem interaction)
    ├── test_pgraphics.cpp
    └── test_callbacks.cpp
```

## Test Descriptions

### Unit Tests

#### test_math.cpp
Tests mathematical utility functions.

| Test | Description |
|------|-------------|
| `Map` | Re-maps a number from one range to another. Verifies linear interpolation across range boundaries. |
| `Lerp` | Linear interpolation between two values at a given alpha (0-1). |
| `Constrain` | Constrains a value to stay within minimum and maximum bounds. |
| `Norm` | Normalizes a value from a given range to 0-1. |
| `Dist2D` | Calculates Euclidean distance between two 2D points. |
| `Dist3D` | Calculates Euclidean distance between two 3D points. |
| `Mag` | Calculates magnitude of a 2D or 3D vector. |
| `RadiansDegrees` | Converts between radians and degrees. |
| `TrigFunctions` | Tests sin, cos, atan2 functions. |
| `Abs` | Absolute value for integers. |
| `FloorCeil` | Floor and ceiling functions. |
| `MinMax` | Minimum and maximum of two values. |

#### test_color.cpp
Tests color creation and manipulation functions.

| Test | Description |
|------|-------------|
| `GrayToColor` | Creates a grayscale color from single value (128). Verifies R=G=B=128. |
| `RGBToColor` | Creates RGB color (255, 128, 64). Verifies component extraction. |
| `RGBAToColor` | Creates RGBA color with alpha channel. Verifies all four components. |
| `ColorToComponents` | Tests extracting R, G, B, A from a color value. |
| `AlphaChannel` | Verifies alpha channel is correctly stored and retrieved. |
| `LerpColor` | Blends two colors (black to white) at 50%. Result should be gray ~128. |
| `LerpColorEdges` | Tests lerp at boundaries (0.0 = start color, 1.0 = end color). |
| `Brightness` | Extracts brightness from colors (HSB). Black=0, white/saturated colors=high. |
| `Saturation` | Extracts saturation. Gray=0, pure colors=high. |
| `Hue` | Extracts hue from pure colors. Red=0, green~85, blue~170 (in 0-255 range). |

#### test_noise.cpp
Tests Simplex noise generation.

| Test | Description |
|------|-------------|
| `BasicOutput` | Verifies noise returns values in [-1, 1] range. |
| `Deterministic` | Same input coordinates always produce same output. |
| `DifferentInputsDifferentOutput` | Adjacent coordinates produce different values. |
| `Range` | Samples noise across range [0, 10) and verifies all values in [-1, 1]. |
| `2DContinuity` | Nearby 2D coordinates produce similar values (difference < 50% of range). |
| `3DContinuity` | Nearby 3D coordinates produce similar values. |
| `OctaveNoise` | Tests 1D/2D/3D noise functions all return valid ranges. |

#### test_audio_buffer.cpp
Tests audio buffer interleaving utilities.

| Test | Description |
|------|-------------|
| `MergeInterleavedStereo` | Merges separate L/R arrays into interleaved format (L,R,L,R...). |
| `SplitInterleavedStereo` | Splits interleaved buffer back into separate L/R arrays. |
| `MergeInterleavedStereoRoundTrip` | Merge then split should recover original data exactly. |
| `ZeroInput` | Handles silent (all zeros) input correctly. |
| `SingleFrame` | Handles single frame (2 samples) correctly. |

#### test_vertex.cpp
Tests the Vertex structure used in 3D rendering.

| Test | Description |
|------|-------------|
| `DefaultConstruction` | Default vertex at origin with white color (1,1,1,1). |
| `PositionConstruction` | Vertex with specified position (1,2,3). |
| `FullConstruction` | Vertex with position, color, and texture coordinates. |
| `DefaultNormal` | Default normal vector is (0,0,0). |
| `CopyConstruction` | Copying a vertex preserves position. |
| `Assignment` | Assignment operator works correctly. |
| `Size` | Vertex struct is 64 bytes. |

#### test_triangulator.cpp
Tests polygon triangulation using the Earcut library.

| Test | Description |
|------|-------------|
| `EmptyInput` | Empty input produces empty output. |
| `TriangleOutput` | Single triangle input produces valid output (3+ vertices). |
| `QuadOutput` | Quad (4 vertices) produces 6 vertices (2 triangles). |
| `Vec2Triangulation` | Tests vec2 input variant (2D points). |
| `WindingRule` | Tests WINDING_ODD winding rule. |

#### test_ushape.cpp
Tests the UShape polygon rendering structure.

| Test | Description |
|------|-------------|
| `DefaultConstruction` | Default shape is POLYGON mode, filled=true, no vertices. |
| `AddVertex` | Vertices can be added to shape. |
| `ShapeModes` | Supports POLYGON, TRIANGLES, LINES, TRIANGLE_FAN modes. |
| `FilledState` | Can toggle filled state. |
| `ClosedShape` | Can mark shape as closed. |
| `TextureCoords` | Vertices have texture coordinates. |
| `VertexColors` | Vertices support per-vertex colors. |
| `TextureId` | Shape can reference a texture by ID. |

#### test_frame_statistics.cpp
Tests frame statistics tracking structure.

| Test | Description |
|------|-------------|
| `DefaultConstruction` | Default stats are all zeros/empty. |
| `FieldAssignment` | All fields can be assigned values. |
| `ToString` | to_string() produces human-readable output with field names. |
| `ShapeCounts` | Tests all shape type counters (opaque, transparent, instanced, etc.). |

### Integration Tests

#### test_pgraphics.cpp
Headless rendering tests using SDL2D backend.

| Test | Description |
|------|-------------|
| `Background` | Sets background color to green (0,255,0). Center pixel should be green. |
| `FilledRect` | Draws red filled rectangle. Verifies red pixels inside, black outside. |
| `Ellipse` | Draws blue ellipse. Center pixel should be blue. |
| `Circle` | Draws cyan circle. Center pixel should be cyan. |
| `Line` | Draws white line. Pixels on line should be non-black. |
| `PushPopMatrix` | Tests translate/pop matrix operations don't crash. |

#### test_callbacks.cpp
Tests the weak-linked callback registration system.

| Test | Description |
|------|-------------|
| `Registration` | Register callbacks for setup/draw/update/shutdown and verify they're called. |
| `MultipleCalls` | Same callback can be invoked multiple times. |

## Test Framework

The test harness (`TestHarness.h`) provides:

- `TEST(name, case)` - Simple test case
- `FIXTURE_TEST(Fixture, name)` - Test with setUp()/tearDown()
- `CHECK(condition)` - Boolean assertion
- `CHECK_EQ(a, b)` - Equality assertion
- `CHECK_NEAR(a, b, epsilon)` - Floating-point comparison
- `CHECK_ARRAY_EQ(a, b, n)` - Array comparison
- `CHECK_THROW(expr, type)` - Exception assertion
- `CHECK_TRUE/CHECK_FALSE` - Explicit boolean checks
- `SKIP(msg)` - Skip test with message

## Coverage Goals

| Category | Target | Priority |
|----------|--------|----------|
| Pure logic (math, noise) | 90%+ | High |
| Mockable code (audio, callbacks) | 70%+ | High |
| Audio DSP | 50%+ | Medium |
| Graphics rendering | 30%+ | Medium |

## Adding New Tests

1. Add test file to `unit/` or `integration/`
2. Include `TestHarness.h`
3. Use `TEST()` or `FIXTURE_TEST()` macros
4. Rebuild: `cmake --build build`
