import std;
import mcpplibs.mtest;
import skl.mics.runtime;

using namespace mcpplibs::mtest;

UTest registry_register{"Registry stores and finds a type", [] {
                            auto &registry = skl::mics::rt::Registry::instance();
                            skl::mics::rt::TypeInfo info;
                            info.name = "ProbeRegistryTest";
                            info.type_id = {0x1234, 0x5678};
                            info.kind = skl::mics::rt::Kind::Struct;
                            info.size = sizeof(int);

                            registry.register_type(info);
                            expect(registry.type_count() >= 1);
                            expect(registry.find_by_name("ProbeRegistryTest") != nullptr);
                            expect(registry.find_by_id({0x1234, 0x5678}) != nullptr);
                            expect(registry.find_by_name("missing") == nullptr);
                        }};
