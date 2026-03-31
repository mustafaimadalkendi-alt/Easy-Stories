# Spec: Camera & Light Completion, Improvement, and Stabilization

**Branch:** `feature/camera-light`
**Reference:** [Processing Lights & Camera](https://processing.org/reference/#lights-camera)
**Status:** Implementation plan — tracks delta between current Umfeld state and full Processing parity.

---

## 1. Audit Summary

### 1.1 Current Implementation Status

| Function                                     | Status        | Notes                                                                                                                     |
|----------------------------------------------|---------------|---------------------------------------------------------------------------------------------------------------------------|
| `camera()`                                   | ✅ Implemented | matches Processing default                                                                                                |
| `camera(eye, center, up)`                    | ✅ Implemented |                                                                                                                           |
| `beginCamera()`                              | ⚠️ Broken     | base impl exists; global wrapper **commented out**                                                                        |
| `endCamera()`                                | ⚠️ Broken     | base impl exists; global wrapper **commented out**                                                                        |
| `perspective(fovy, aspect, near, far)`       | ⚠️ Bug        | param named `fovYDegrees` but GLM takes **radians**; no zero-arg overload                                                 |
| `ortho(l,r,b,t,near,far)`                    | ✅ Implemented | no zero-arg overload                                                                                                      |
| `frustum(l,r,b,t,near,far)`                  | ✅ Implemented |                                                                                                                           |
| `printCamera()`                              | ✅ Implemented |                                                                                                                           |
| `printProjection()`                          | ✅ Implemented |                                                                                                                           |
| `lights()`                                   | ⚠️ Bug        | directional light direction wrong: `(0,0,1)` should be `(0,0,-1)`; also sets material properties that Processing does not |
| `noLights()`                                 | ✅ Implemented |                                                                                                                           |
| `ambientLight(r,g,b)`                        | ✅ Implemented |                                                                                                                           |
| `ambientLight(r,g,b,x,y,z)`                  | ✅ Implemented |                                                                                                                           |
| `directionalLight(r,g,b,nx,ny,nz)`           | ✅ Implemented |                                                                                                                           |
| `pointLight(r,g,b,x,y,z)`                    | ✅ Implemented |                                                                                                                           |
| `spotLight(r,g,b,x,y,z,nx,ny,nz,angle,conc)` | ✅ Implemented |                                                                                                                           |
| `lightFalloff(const,lin,quad)`               | ✅ Implemented |                                                                                                                           |
| `lightSpecular(r,g,b)`                       | ✅ Implemented |                                                                                                                           |
| `normal(x,y,z)`                              | ⚠️ Missing    | only 4-arg overload `normal(x,y,z,w)` exists; no 3-arg convenience                                                        |
| `ambient(r,g,b)`                             | ✅ Implemented |                                                                                                                           |
| `emissive(r,g,b)`                            | ✅ Implemented |                                                                                                                           |
| `specular(r,g,b)`                            | ✅ Implemented |                                                                                                                           |
| `shininess(s)`                               | ✅ Implemented |                                                                                                                           |
| `modelX(x,y,z)`                              | ❌ Missing     | no public API; internal `to_world_space()` exists                                                                         |
| `modelY(x,y,z)`                              | ❌ Missing     |                                                                                                                           |
| `modelZ(x,y,z)`                              | ❌ Missing     |                                                                                                                           |
| `screenX(x,y,z)`                             | ❌ Missing     | no public API; internal `to_screen_space()` exists                                                                        |
| `screenY(x,y,z)`                             | ❌ Missing     |                                                                                                                           |
| `screenZ(x,y,z)`                             | ❌ Missing     |                                                                                                                           |

---

## 2. Bugs to Fix

### BUG-1: `beginCamera()`/`endCamera()` wrappers commented out

**File:** `umfeld/src/UmfeldFunctionsGraphics.cpp` (lines 791–803)
**Problem:** The global wrappers are commented out, making `beginCamera()`/`endCamera()` inaccessible from user sketches.
**Fix:** Uncomment both wrappers. Also add declarations to `umfeld/include/UmfeldFunctionsGraphics.h`.

### BUG-2: `perspective()` parameter naming confusion

**File:** `umfeld/src/UmfeldFunctionsGraphics.cpp` (line 825)
**Problem:** Wrapper parameter is named `fovYDegrees` but `glm::perspective()` expects **radians**, and Processing also uses radians for `perspective(fovy, ...)`. The name misleads callers.
**Fix:** Rename parameter to `fovy` in both the declaration and the wrapper. Behavior (radians in, radians passed to GLM) is already correct.

### BUG-3: `lights()` default directional light direction wrong

**File:** `umfeld/src/PGraphicsOpenGL_3.cpp` (line 816)
**Problem:** `directionalLight(0.5, 0.5, 0.5, 0, 0, 1)` — but Processing spec says direction is `(0, 0, -1)` (light coming from behind the camera, hitting front-facing objects).
**Fix:** Change to `directionalLight(128/255.0f, 128/255.0f, 128/255.0f, 0, 0, -1)`.

### BUG-4: `lights()` sets material properties — Processing does not

**File:** `umfeld/src/PGraphicsOpenGL_3.cpp` (lines 808–813)
**Problem:** Umfeld's `lights()` sets `ambient()`, `specular()`, `emissive()`, `shininess()` as side-effects. Processing's `lights()` only sets: ambient light, directional light, `lightFalloff(1,0,0)`, `lightSpecular(0,0,0)`. It does NOT change material properties.
**Fix:** Remove material-property calls from `lights()`. These belong in `setup()` or the user's draw loop, not inside `lights()`.

### BUG-5: `normal()` missing 3-argument overload

**File:** `umfeld/include/PGraphics.h`, `umfeld/src/PGraphics.cpp`, and wrappers
**Problem:** Only `normal(x, y, z, w)` is exposed. Processing's `normal(nx, ny, nz)` has no `w`.
**Fix:** Add `void normal(float x, float y, float z)` calling `normal(x, y, z, 0.0f)`.

---

## 3. Missing Features to Add

### FEAT-1: `perspective()` with no arguments

**Processing default:**

```
cameraZ  = (height/2.0) / tan(PI*60.0/360.0)
perspective(PI/3.0, width/height, cameraZ/10.0, cameraZ*10.0)
```

**Add to:** `PGraphics` base class + wrappers.

### FEAT-2: `ortho()` with no arguments

**Processing default:**

```
ortho(-width/2, width/2, -height/2, height/2)
```

Near/far defaults: Processing source uses `[-height, height]` (or camera-based values); for Umfeld use `-height` to `height`.
**Add to:** `PGraphics` base class + wrappers.

### FEAT-3: `modelX(x, y, z)` / `modelY(x, y, z)` / `modelZ(x, y, z)`

**Purpose:** Returns the position of a point after all current model transforms (translate, rotate, scale) have been applied. Useful for anchoring 2D overlays to 3D object positions.

**Implementation:**

```cpp
float PGraphics::modelX(float x, float y, float z) {
    glm::vec4 result = model_matrix * glm::vec4(x, y, z, 1.0f);
    return result.x;
}
// modelY → result.y, modelZ → result.z
```

**Add to:** `PGraphics` base class + `UmfeldFunctionsGraphics` wrappers + header declarations.

### FEAT-4: `screenX(x, y, z)` / `screenY(x, y, z)` / `screenZ(x, y, z)`

**Purpose:** Projects a 3D world-space point through the MVP transform and returns its 2D screen coordinates. Used for HUD elements, labels, and picking.

**Implementation:** Delegate to existing internal `to_screen_space()`:

```cpp
float PGraphics::screenX(float x, float y, float z) {
    glm::vec3 p(x, y, z);
    to_screen_space(p);
    return p.x;
}
// screenY → p.y, screenZ → p.z
```

**Add to:** `PGraphics` base class + `UmfeldFunctionsGraphics` wrappers + header declarations.

---

## 4. Known Deferred Issues (not in scope of this branch)

| Issue                                                            | Location                     | Note                                                                                   |
|------------------------------------------------------------------|------------------------------|----------------------------------------------------------------------------------------|
| Light positions not transformed by modelview matrix              | `PGraphicsOpenGL_3.cpp:944`  | TODO comment exists; complex because lights must be re-submitted each frame            |
| `PGraphicsOpenGL_ES_2_0` lighting parity                         | `PGraphicsOpenGL_ES_2_0.cpp` | Partial stubs; full ES2.0 lighting audit deferred                                      |
| `ambient()` / `specular()` single-value and packed-int overloads | multiple                     | Processing allows `ambient(rgb)`, `ambient(gray)` — only RGB float variant implemented |

---

## 5. Example Tests to Create

Following the convention in `umfeld-examples/`, create one focused example per feature group:

### Examples to add in `umfeld-examples/Advanced/`

| Example               | Demonstrates                                            |
|-----------------------|---------------------------------------------------------|
| `camera-begin-end/`   | `beginCamera()` + `endCamera()` + manual transforms     |
| `camera-perspective/` | `perspective()` with and without arguments; FOV slider  |
| `camera-ortho/`       | `ortho()` with and without arguments                    |
| `coordinates-model/`  | `modelX/Y/Z()` — track a 3D point as it rotates         |
| `coordinates-screen/` | `screenX/Y/Z()` — draw 2D label anchored to a 3D object |

### Examples to add in `umfeld-examples/Basics/lights/`

| Example               | Demonstrates                                                        |
|-----------------------|---------------------------------------------------------------------|
| `Normal/`             | `normal()` with custom geometry via `beginShape/endShape`           |
| `LightFalloff/`       | `lightFalloff()` with a point light                                 |
| `LightSpecular/`      | `lightSpecular()` + `shininess()`                                   |
| `MaterialProperties/` | `ambient()`, `emissive()`, `specular()`, `shininess()` all together |

---

## 6. Processing Defaults Reference

```
// Camera defaults
camera(width/2, height/2, (height/2)/tan(PI*30/180),
       width/2, height/2, 0,
       0, 1, 0)

// Perspective defaults (note: fovy in RADIANS)
cameraZ = (height/2.0) / tan(PI*60.0/360.0)
perspective(PI/3.0, width/height, cameraZ/10.0, cameraZ*10.0)

// Ortho defaults
ortho(-width/2, width/2, -height/2, height/2)

// lights() defaults
ambientLight(128, 128, 128)          // 0.5, 0.5, 0.5
directionalLight(128, 128, 128, 0, 0, -1)
lightFalloff(1, 0, 0)
lightSpecular(0, 0, 0)
// NOTE: lights() does NOT set material properties (ambient, specular, emissive, shininess)
```

---

## 7. Implementation Order

1. **BUG-1** — Uncomment `beginCamera()`/`endCamera()` wrappers
2. **BUG-2** — Fix `perspective()` parameter name
3. **BUG-3** — Fix `lights()` directional direction
4. **BUG-4** — Remove material side-effects from `lights()`
5. **BUG-5** — Add `normal(x,y,z)` 3-arg overload
6. **FEAT-1** — `perspective()` no-arg overload
7. **FEAT-2** — `ortho()` no-arg overload
8. **FEAT-3** — `modelX/Y/Z()`
9. **FEAT-4** — `screenX/Y/Z()`
10. **Examples** — One example per feature group
