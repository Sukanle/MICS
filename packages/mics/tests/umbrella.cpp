import mcpplibs.mtest;
import skl.mics;

using namespace mcpplibs::mtest;

UTest umbrella{"umbrella re-exports the MICS modules", [] {
                   expect(skl::mics::utils::cstr64("mics") != 0);
                   const skl::mics::rt::TypeId a{1, 2};
                   const skl::mics::rt::TypeId b{1, 2};
                   expect(a == b);
               }};
