import std;
import mcpplibs.mtest;
import skl.mics.ct;

using namespace mcpplibs::mtest;

struct Probe {
    int x = 1;

    int f(int value) noexcept { return value; }
    int g(int value) const & { return value; }
    int h(int value, ...) { return value; }
};

enum class Color : std::uint8_t {
    red,
    green
};

UTest var_name{"var_traits carries its template name", [] {
                   using traits = skl::mics::ct::var_traits<int, "value">;
                   expect(traits::name.size() == 5);
                   expect(traits::name.data()[0] == 'v');
               }};

UTest fn_member{"fn_traits member function", [] {
                    using traits = skl::mics::ct::fn_traits<decltype(&Probe::f), Probe, "f">;
                    expect(traits::is_member);
                    expect(!traits::is_variadic);
                    expect(traits::params_count == 1);
                    expect(traits::modifie == skl::mics::ct::fn_qualify::SREFL_NOEXCEPT);
                }};

UTest fn_const_ref{
    "fn_traits const ref function", [] {
        using traits = skl::mics::ct::fn_traits<decltype(&Probe::g), Probe, "g">;
        expect(traits::is_member);
        expect(traits::modifie == (skl::mics::ct::fn_qualify::SREFL_CONST | skl::mics::ct::fn_qualify::SREFL_LVALUE));
    }};

UTest fn_variadic{"fn_traits variadic function", [] {
                      using traits = skl::mics::ct::fn_traits<decltype(&Probe::h), Probe, "h">;
                      expect(traits::is_variadic);
                      expect((traits::modifie & skl::mics::ct::fn_qualify::SREFL_VARIADIC) != 0);
                  }};

UTest fn_free{"fn_traits free function pointer", [] {
                  using free_fn = void (*)(int) noexcept;
                  using traits = skl::mics::ct::fn_traits<free_fn, void, "free">;
                  expect(!traits::is_member);
                  expect(!traits::is_variadic);
                  expect(traits::params_count == 1);
                  expect(traits::modifie == skl::mics::ct::fn_qualify::SREFL_NOEXCEPT);
              }};

UTest field_variable{"field_traits member variable", [] {
                         using traits = skl::mics::ct::field_traits<decltype(&Probe::x), Probe, "x">;
                         expect(traits::is_member());
                         expect(traits::is_variable());
                         expect(!traits::is_function());
                         expect(traits::from_TempName().size() == 1);
                         expect(traits::from_TempName().data()[0] == 'x');
                     }};

UTest field_function{"field_traits member function", [] {
                         using traits = skl::mics::ct::field_traits<decltype(&Probe::f), Probe, "f">;
                         expect(traits::is_member());
                         expect(traits::is_function());
                         expect(!traits::is_variable());
                     }};

UTest field_free_variable{"field_traits free variable", [] {
                              using traits = skl::mics::ct::field_traits<int, void, "free_var">;
                              expect(!traits::is_member());
                              expect(traits::is_variable());
                              expect(!traits::is_function());
                          }};

UTest field_free_function{"field_traits free function", [] {
                              using traits = skl::mics::ct::field_traits<void(int) noexcept, void, "free_fn">;
                              expect(!traits::is_member());
                              expect(traits::is_function());
                              expect(traits::is_noexcept());
                              expect(traits::params_count() == 1);
                          }};

UTest enum_traits{"enum_traits detects scoped enums", [] {
                      using traits = skl::mics::ct::enum_traits<Color>;
                      expect(traits::is_scoped);
                      expect(std::is_same_v<traits::underlying_t, std::uint8_t>);
                  }};
