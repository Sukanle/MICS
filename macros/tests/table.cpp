import mcpplibs.mtest;
import skl.mics.comptime;
import skl.mics.runtime;
import skl.mics.utils;
#include <MICS.h>

using namespace mcpplibs::mtest;

struct TableProbe {
    int a = 1;
    double b = 2.0;

    int add(int x, int y) { return x + y; }
    int get() const noexcept { return a; }
    int over(int x) { return x + 1; }
    double over(double x) { return x + 0.5; }
};

// Fields of different types use separate homogeneous tables.
SKL_RFS_TABLE_BEGIN(table_probe_ints)
SKL_RFS_TABLE_FIELD(TableProbe, a)
SKL_RFS_TABLE_END()

SKL_RFS_TABLE_BEGIN(table_probe_doubles)
SKL_RFS_TABLE_FIELD(TableProbe, b)
SKL_RFS_TABLE_END()

// Methods of different signatures use separate homogeneous tables.
SKL_RFS_METHOD_TABLE_BEGIN(table_probe_add)
SKL_RFS_METHOD(TableProbe, add)
SKL_RFS_METHOD_TABLE_END()

SKL_RFS_METHOD_TABLE_BEGIN(table_probe_get)
SKL_RFS_METHOD(TableProbe, get)
SKL_RFS_METHOD_TABLE_END()

SKL_RFS_METHOD_TABLE_BEGIN(table_probe_over_int)
SKL_RFS_METHOD_OVR(TableProbe, over, int (TableProbe::*)(int))
SKL_RFS_METHOD_TABLE_END()

static_assert(table_probe_ints.size() == 1);
static_assert(table_probe_doubles.size() == 1);
static_assert(table_probe_add.size() == 1);
static_assert(table_probe_get.size() == 1);
static_assert(table_probe_over_int.size() == 1);

UTest table_field{"compact field table", [] {
                      TableProbe probe;
                      skl::mics::ct::for_each_table_field(table_probe_ints, [&](const auto &field) {
                          expect(skl::mics::utils::string_view{field.name} == "a");
                          expect(probe.*(field.ptr) == 1);
                      });
                  }};

UTest table_method{"compact method table", [] {
                       TableProbe probe;
                       int sum = 0;
                       skl::mics::ct::for_each_table_method(
                           table_probe_add, [&](const auto &method) { sum += (probe.*(method.ptr))(3, 4); });
                       expect(sum == 7);
                   }};

UTest table_overload{"compact overload table", [] {
                         TableProbe probe;
                         int result = 0;
                         skl::mics::ct::for_each_table_method(
                             table_probe_over_int, [&](const auto &method) { result = (probe.*(method.ptr))(41); });
                         expect(result == 42);
                     }};
