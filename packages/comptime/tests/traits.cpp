import std;
import mcpplibs.mtest;
import skl.mics.comptime;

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

template<typename T>
struct integral_pred {
    static constexpr bool value = std::is_integral_v<T>;
};

template<typename T, typename U>
struct same_as_pred {
    static constexpr bool value = std::is_same_v<T, U>;
};

static_assert(skl::mics::ct::function_type<void(int)>);
static_assert(skl::mics::ct::function_type<void (*)(int)>);
static_assert(skl::mics::ct::function_type<decltype(&Probe::f)>);
static_assert(!skl::mics::ct::function_type<int>);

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

UTest fp_filter{"fp::filter keeps matching types", [] {
                    using input = skl::mics::ct::type_list<double, int, char>;
                    using only_integral = skl::mics::ct::fp::filter<input, integral_pred>;
                    expect(std::is_same_v<only_integral, skl::mics::ct::type_list<int, char>>);
                }};

UTest fp_filter_args{"fp::filter_args forwards its extra argument", [] {
                         using input = skl::mics::ct::type_list<int, double, float>;
                         using only_double = skl::mics::ct::fp::filter_args<input, same_as_pred, double>;
                         expect(std::is_same_v<only_double, skl::mics::ct::type_list<double>>);
                     }};

UTest fp_filter_empty{"fp::filter produces an empty type_list", [] {
                          using no_match =
                              skl::mics::ct::fp::filter<skl::mics::ct::type_list<double, float>, integral_pred>;
                          using no_input = skl::mics::ct::fp::filter<skl::mics::ct::type_list<>, integral_pred>;
                          expect(std::is_same_v<no_match, skl::mics::ct::type_list<>>);
                          expect(std::is_same_v<no_input, skl::mics::ct::type_list<>>);
                      }};

UTest fp_unique{"fp::unique removes duplicates", [] {
                    using input = skl::mics::ct::type_list<int, double, int>;
                    using unique = skl::mics::ct::fp::unique<input>;
                    expect(std::is_same_v<unique, skl::mics::ct::type_list<int, double>>);
                }};

UTest fp_nth{"fp::nth selects by index", [] {
                 using input = skl::mics::ct::type_list<int, double, char>;
                 expect(std::is_same_v<skl::mics::ct::fp::nth<input, 0>, int>);
                 expect(std::is_same_v<skl::mics::ct::fp::nth<input, 2>, char>);
             }};

UTest fp_count{"fp::count folds the predicate", [] {
                   using input = skl::mics::ct::type_list<int, double, char, long>;
                   expect(skl::mics::ct::fp::count<input, integral_pred> == 3);
                   expect(skl::mics::ct::fp::count<skl::mics::ct::type_list<>, integral_pred> == 0);
               }};

UTest fp_find_index{"fp::find_index locates a type", [] {
                        using input = skl::mics::ct::type_list<int, double, char>;
                        expect(skl::mics::ct::fp::find_index<input, double> == 1);
                        expect(skl::mics::ct::fp::find_index<input, char> == 2);
                    }};

UTest fp_remove{"fp::remove drops every match", [] {
                    using input = skl::mics::ct::type_list<int, double, int, char>;
                    using removed = skl::mics::ct::fp::remove<input, int>;
                    expect(std::is_same_v<removed, skl::mics::ct::type_list<double, char>>);
                }};
