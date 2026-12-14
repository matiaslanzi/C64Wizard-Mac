// Entry point of debugsession_tests: GoogleTest with a QCoreApplication for the Qt event loop.

#include <gtest/gtest.h>

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
