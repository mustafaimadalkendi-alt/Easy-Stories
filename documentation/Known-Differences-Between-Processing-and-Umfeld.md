# Known Differences Between Processing and Umfeld

Java and C++ are similar in some aspects, but are very different in many others. a lot of the syntactic differences between *Processing* and *Umfeld* stem from these differences, while a few others are more or less developer decisions.

- elements in `println()` must be concatenated with `,` rather than `+` e.g `println("hello ", 23, " world");` @reason(raw strings cannot be concatenated with a `+` in C++ as they can be in Java)
- the properties `mousePressed` + `keyPressed` are renamed to `isMousePressed` and `isKeyPressed` @reason(in *Processing* the property `mousePressed` and the callback method `mousePressed` carry the same name. in C++ it is not allowed to have a field or property and a method with the same name)
- `fill(float)` can be explicitly differentiated from `fill_color(color_t)` e.g `fill(1.0f)` or `fill_color(0xFF44FF88)` ( the same is true for `stroke` and `background` ) @reason(C/C++ may find two methods that only differ in their parameter types ( i.e `float` and `color_t` ) ambiguous)
- mixing `float` and `double` types in templated functions ( e.g `constraint` or `map` ) can cause compilation errors
- libraries are handled differently in Umfeld
