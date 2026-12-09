import std;
import mcpplibs.mtest;
import skl.mics.utils;

using namespace mcpplibs::mtest;

UTest hash{"cstr64 hashes a string", [] { expect(skl::mics::utils::cstr64("x") != 0); }};

UTest type_hash{"type_hash distinguishes types", [] {
                    expect(skl::mics::utils::type_hash<int>() != skl::mics::utils::type_hash<double>());
                    expect(skl::mics::utils::type_hash<int>() == skl::mics::utils::type_hash_v<int>);
                }};

UTest string_view{"string_view borrows text", [] {
                      skl::mics::utils::string_view view{"hello"};
                      expect(view.size() == 5);
                      expect(view.data()[0] == 'h');
                      expect(!view.empty());
                  }};

UTest span{"span sees an array", [] {
               int data[3]{1, 2, 3};
               skl::mics::utils::span<int> view{data};
               expect(view.size() == 3);
               expect(view[1] == 2);
               expect(view.first(2).size() == 2);
           }};

UTest vector_builder{"vector_builder builds a vector", [] {
                         skl::mics::utils::vector_builder<int> builder;
                         builder.emplace_back(1);
                         builder.emplace_back(2);
                         auto values = std::move(builder).build();
                         expect(values.size() == 2);
                         expect(values[0] == 1);
                         expect(values[1] == 2);
                     }};
