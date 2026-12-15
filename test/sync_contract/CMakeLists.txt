add_executable(SyncContractTest
  SyncContractTest.cpp
  ${REPO_ROOT}/lib/SyncContract/SyncContract.cpp)
target_include_directories(SyncContractTest PRIVATE ${REPO_ROOT}/lib/SyncContract)
target_compile_features(SyncContractTest PRIVATE cxx_std_20)
target_compile_options(SyncContractTest PRIVATE -Wall -Wextra -Werror -pedantic)
add_test(NAME SyncContractTest COMMAND SyncContractTest)
