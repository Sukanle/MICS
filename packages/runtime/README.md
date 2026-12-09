# runtime

MICS runtime reflection metadata, the dynamic registry, `Any`, type hashing and the reflected type/field/function/enum records.

```cpp
import skl.mics.runtime;

skl::mics::rt::TypeId id{1, 2};
```

The package root is `skl.mics.runtime`; its partitions cover configuration, `Any`, type hashing, registry, the type/field/function/enum info records and the reflection facade.

Runtime imports `skl.mics.utils` for containers, spans, strings and hashing. Its optional `AutoReflect` partition consumes the comptime package's `skl.mics.comptime:reflect.std` partition for the C++26 reflection path.

```bash
mcpp build
mcpp test
mcpp pack
```
