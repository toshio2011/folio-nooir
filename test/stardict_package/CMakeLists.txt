add_executable(StarDictZipPackageTest
  StarDictZipPackageTest.cpp
  DictZipStub.cpp
  ${REPO_ROOT}/src/util/StarDictZipPackage.cpp
  ${REPO_ROOT}/src/util/HalStarDictPackageInstaller.cpp)
target_include_directories(StarDictZipPackageTest BEFORE PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/stubs)
target_include_directories(StarDictZipPackageTest PRIVATE ${REPO_ROOT}/src ${REPO_ROOT}/src/util ${REPO_ROOT}/lib)
target_compile_features(StarDictZipPackageTest PRIVATE cxx_std_20)
target_link_libraries(StarDictZipPackageTest PRIVATE GTest::gtest_main)
gtest_discover_tests(StarDictZipPackageTest)
