# CT

MICS compile-time reflection and traits modules.

```cpp
import skl.mics.comptime;

using traits = skl::mics::ct::var_traits<int, "value">;
```

The package root is `skl.mics.comptime`; its partitions cover configuration, function pointers, variable/field traits, enum traits and the reflection facade.

Comptime imports `skl.mics.utils` for containers, strings and hashing. `modules/StdReflect.cppm` is the package-local C++26 reflection partition; the macro registration header is shipped by `packages/mics/include/SKL/MICS/MICS.h`, and `FnTraits` includes the `SKL/HLMD/HLMD.h` macro header.

```bash
mcpp build
mcpp test
mcpp pack
```
