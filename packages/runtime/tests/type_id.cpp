import std;
import mcpplibs.mtest;
import skl.mics.runtime;

using namespace mcpplibs::mtest;

UTest type_id{"TypeId identity", [] {
                  skl::mics::rt::TypeId a{1, 2};
                  skl::mics::rt::TypeId b{1, 2};
                  expect(a == b);
              }};
