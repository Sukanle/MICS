import mcpplibs.mtest;
import skl.mics.comptime;
import skl.mics.runtime;
import skl.mics.utils;
#include <MICS.h>

using namespace mcpplibs::mtest;

struct MacrosProbe {
    int x = 1;
};

enum class MacrosColor {
    red,
    green
};

STATIC_TYPE_TAG(MacrosProbe, "MacrosProbe");
STATIC_TYPE_TAG(MacrosColor, "MacrosColor");

SKL_RFS_CLASS(MacrosProbe)
SKL_RFS_PROPERTY(x)
SKL_RFS_CLASS()

SKL_RFD_REGISTER_BEGIN(MacrosProbe)
SKL_RFD_FIELD(x)
SKL_RFD_REGISTER_END()

SKL_RFD_ENUM_BEGIN(MacrosColor)
SKL_RFD_ENUM_VALUE(MacrosColor::red, "red")
SKL_RFD_ENUM_VALUE(MacrosColor::green, "green")
SKL_RFD_ENUM_END()

UTest macros_static{"static registration macros compile", [] { expect(MacrosProbe{}.x == 1); }};

UTest macros_dynamic{"dynamic registration macros register types", [] {
                         auto &registry = skl::mics::rt::Registry::instance();
                         expect(registry.find_by_name("MacrosProbe") != nullptr);
                         expect(registry.find_by_name("MacrosColor") != nullptr);
                     }};
