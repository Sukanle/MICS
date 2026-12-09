# mics

Umbrella package for MICS. `import skl.mics;` re-exports the utility, compile-time and runtime reflection modules.

```cpp
import skl.mics;
```

The macro registration API is shipped as `include/SKL/MICS/MICS.h`; import the modules first, then include the header:

```cpp
import skl.mics;
#include <SKL/MICS/MICS.h>
```

```bash
mcpp build
mcpp test
mcpp pack
```
