#
# Louhi - The Distributed Compute Layer
#
# Copyright (C) 2026 Tom Cully <mail@tomcully.com>
# Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
#

# The compute layer. Public headers are louhi/include/louhi/*.h, included as
# "louhi/x.h"; everything else is included from the repository root as
# "louhi/<subsystem>/x.h". Static, as Manannan's core is: Louhi ships no
# headers and no other program links it, so it is linked into louhi-node and
# louhi-ctl and never installed (docs/packaging.md).
add_library(louhi STATIC
  admit/agreement.cpp
  admit/registers.cpp
  agent/agent.cpp
  agent/specs.cpp
  agent/store_bindings.cpp
  api/admin_auth.cpp
  api/admin_errors.cpp
  api/admin_node.cpp
  api/admin_page.cpp
  api/admin_routes.cpp
  api/admin_task_routes.cpp
  api/api.cpp
  api/auth.cpp
  api/client.cpp
  api/http.cpp
  api/json.cpp
  api/openapi.cpp
  api/routes.cpp
  api/tls.cpp
  events/events.cpp
  model/codec.cpp
  model/image.cpp
  model/keys.cpp
  model/names.cpp
  model/network.cpp
  model/records.cpp
  model/settle.cpp
  net/firewall.cpp
  net/host.cpp
  node/reporter.cpp
  node/settler.cpp
  node/status.cpp
  runtime/docker/api.cpp
  runtime/docker/docker_driver.cpp
  runtime/docker/local_http.cpp
  runtime/driver.cpp
  runtime/host_files.cpp
  runtime/labels.cpp
  runtime/registries.cpp
  store/dagda_store.cpp
  store/memory_store.cpp
  store/replace.cpp
  store/tasks.cpp
  version.cpp
)
target_include_directories(louhi
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/generated>
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}>
)
target_link_libraries(louhi
  PUBLIC dannan::dannan Boost::headers OpenSSL::SSL OpenSSL::Crypto Threads::Threads
  PRIVATE louhi_warnings
)
if(LOUHI_BUILD_LUGH)
  target_sources(louhi PRIVATE auth/lugh.cpp ctl/credential_file.cpp ctl/ctl.cpp)
  target_link_libraries(louhi PUBLIC lugh::client PRIVATE yaml-cpp::yaml-cpp)
  target_compile_definitions(louhi PUBLIC LOUHI_WITH_LUGH=1)
endif()
if(LOUHI_BUILD_DAGDA)
  target_sources(louhi PRIVATE store/dagda_space.cpp)
  target_link_libraries(louhi PUBLIC dagda::dagda)
  target_compile_definitions(louhi PUBLIC LOUHI_WITH_DAGDA=1)
endif()
if(LOUHI_BUILD_LIR)
  target_sources(louhi PRIVATE events/lir.cpp)
  target_link_libraries(louhi PUBLIC lir::client)
  target_compile_definitions(louhi PUBLIC LOUHI_WITH_LIR=1)
endif()
