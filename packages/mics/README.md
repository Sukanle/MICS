# mics

Umbrella package for MICS. `import skl.mics;` re-exports the utility, compile-time and runtime reflection modules.

```cpp
import skl.mics;
```

The macro registration API lives at the repository root in `macros/MICS.h`; import the module first, then include the header:

```cpp
import skl.mics;
#include "macros/MICS.h"
```

```bash
mcpp build
mcpp test
mcpp pack
```
