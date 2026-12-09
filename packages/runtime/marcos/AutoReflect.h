import skl.mics.runtime;
#if SKL_MICS_USE_STD_REFLECTION
// Automatic dynamic registration.  These macros are only defined when the
// C++26 backend is enabled; the macro backend keeps SKL_RFD_CLASS/SKL_RFD_ENUM.
#  define SKL_RFD_AUTO(ClassName)                                                               \
      static void _dyn_refl_auto_register_##ClassName();                                        \
      namespace {                                                                               \
      struct _dyn_refl_auto_init_##ClassName {                                                  \
          _dyn_refl_auto_init_##ClassName() noexcept { _dyn_refl_auto_register_##ClassName(); } \
      } _dyn_refl_auto_init_inst_##ClassName;                                                   \
      }                                                                                         \
      static void _dyn_refl_auto_register_##ClassName() {                                       \
          static bool _dyn_refl_auto_registered_##ClassName = false;                            \
          if (_dyn_refl_auto_registered_##ClassName) return;                                    \
          _dyn_refl_auto_registered_##ClassName = true;                                         \
          ::skl::mics::ct::register_reflected_class<ClassName>(#ClassName);                     \
      }

#  define SKL_RFD_ENUM_AUTO(EnumName)                                                                   \
      static void _dyn_refl_auto_register_enum_##EnumName();                                            \
      namespace {                                                                                       \
      struct _dyn_refl_auto_init_enum_##EnumName {                                                      \
          _dyn_refl_auto_init_enum_##EnumName() noexcept { _dyn_refl_auto_register_enum_##EnumName(); } \
      } _dyn_refl_auto_init_enum_inst_##EnumName;                                                       \
      }                                                                                                 \
      static void _dyn_refl_auto_register_enum_##EnumName() {                                           \
          static bool _dyn_refl_auto_registered_enum_##EnumName = false;                                \
          if (_dyn_refl_auto_registered_enum_##EnumName) return;                                        \
          _dyn_refl_auto_registered_enum_##EnumName = true;                                             \
          ::skl::mics::ct::register_reflected_enum<EnumName>(#EnumName);                                \
      }
#endif   // SKL_MICS_USE_STD_REFLECTION
