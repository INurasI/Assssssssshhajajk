# CI link-smoke stub sources (no game data): stand-ins for the codegen output
# of scripts/generate.sh. Linked only with -DMINININJAS_LINK_SMOKE=ON.
# The real generated sources.cmake lists thousands of minininjas_recomp.N.cpp.
set(GENERATED_SOURCES
  "${CMAKE_CURRENT_LIST_DIR}/minininjas_init.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/minininjas_register.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/minininjas_guest_stubs.cpp")
