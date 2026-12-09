import std;
import mcpplibs.mtest;
import skl.mics.runtime;

using namespace mcpplibs::mtest;

UTest any_int{"Any holds an int", [] {
                  skl::mics::rt::Any value{42};
                  expect(value.has_value());
                  expect(value.try_cast<int>() != nullptr);
                  expect(*value.try_cast<int>() == 42);
                  expect(value.try_cast<double>() == nullptr);
                  expect(value.type_id() == skl::mics::rt::Any::type_id_of<int>());
              }};

UTest any_copy{"Any copies its value", [] {
                   skl::mics::rt::Any original{7};
                   skl::mics::rt::Any copy{original};
                   expect(copy.has_value());
                   expect(*copy.try_cast<int>() == 7);
                   expect(copy.type_id() == original.type_id());
               }};
