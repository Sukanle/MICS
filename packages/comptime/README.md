# CT

MICS compile-time reflection and traits modules.

```cpp
import skl.mics.ct;

using traits = skl::mics::ct::var_traits<int, "value">;
```

The package root is `skl.mics.ct`; its partitions cover configuration, function pointers, variable/field traits, enum traits and the reflection facade.

Comptime imports `skl.mics.utils` for containers, strings and hashing. `include/SKL/MICS/CT/StdReflect.hpp` is the package-local C++26 reflection switch; `FnTraits` still includes the `SKL/HLMD/HLMD.h` macro header.

```bash
mcpp build
mcpp test
mcpp pack
```
