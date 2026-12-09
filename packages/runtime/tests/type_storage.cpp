import std;
import mcpplibs.mtest;
import skl.mics.runtime;
import skl.mics.utils;

using namespace mcpplibs::mtest;

UTest storage_own{"TypeStorage owns a copy", [] {
                      skl::mics::rt::TypeStorage storage;
                      int data[3]{1, 2, 3};
                      auto owned = storage.own<int>(skl::mics::utils::as_span(data));
                      expect(owned.size() == 3);
                      expect(owned[0] == 1);
                      expect(owned[2] == 3);
                      storage.freeze();
                      expect(storage.frozen());
                      expect(storage.valid());
                  }};
