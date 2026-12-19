add_subdirectory (common common)

macro(__add_benchmark LIB LIB_CMAKE NAME TYPE)
  add_executable(${LIB}_${NAME}_${TYPE} ${LIB}/${NAME}_${TYPE}.cpp)

  target_include_directories(${LIB}_${NAME}_${TYPE} PRIVATE
      ${PROJECT_SOURCE_DIR}/external/mata/include
  )

  target_link_libraries(${LIB}_${NAME}_${TYPE} PRIVATE ${LIB_CMAKE})
  target_link_libraries(${LIB}_${NAME}_${TYPE} PRIVATE common)

  if (BDD_BENCHMARK_GRENDEL)
    target_compile_definitions(${LIB}_${NAME}_${TYPE} PRIVATE BDD_BENCHMARK_GRENDEL)
  endif()
  if (BDD_BENCHMARK_INCL_INIT)
    target_compile_definitions(${LIB}_${NAME}_${TYPE} PRIVATE BDD_BENCHMARK_INCL_INIT)
  endif()
  if (BDD_BENCHMARK_STATS)
    target_compile_definitions(${LIB}_${NAME}_${TYPE} PRIVATE BDD_BENCHMARK_STATS)
  endif()
  if (BDD_BENCHMARK_WAIT)
    target_compile_definitions(${LIB}_${NAME}_${TYPE} PRIVATE BDD_BENCHMARK_WAIT)
    set_target_properties(${LIB}_${NAME}_${TYPE} PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}/bin"
    )
  endif()
endmacro(__add_benchmark)

macro(add_bdd_benchmark NAME)
  if (MATA)
    __add_benchmark(mata libmata ${NAME} bdd)
    set_target_properties(mata_${NAME}_bdd PROPERTIES C_STANDARD 17 CXX_STANDARD 17)
  endif (MATA)
endmacro(add_bdd_benchmark)

macro(add_benchmark NAME)
  add_bdd_benchmark(${NAME})
endmacro(add_benchmark)

macro(link_bdd_extra NAME EXTRA_LIB)
  if (MATA)
    target_link_libraries(mata_${NAME}_bdd PRIVATE ${EXTRA_LIB})
  endif (MATA)
endmacro(link_bdd_extra)

macro(link_extra NAME EXTRA_LIB)
  link_bdd_extra(${NAME} ${EXTRA_LIB})
endmacro(link_extra)

# ---------------------------------------------------------------------------- #
# Combinatorial Benchmarks
add_benchmark(game-of-life)
add_benchmark(hamiltonian)
add_benchmark(queens)
add_benchmark(tic-tac-toe)

# ---------------------------------------------------------------------------- #
# Verification
add_bdd_benchmark(mcnet)
link_bdd_extra(mcnet Boost::boost)
link_bdd_extra(mcnet pugixml)

add_benchmark(picotrav)
link_extra(picotrav libblifparse)

add_bdd_benchmark(qbf)

# ---------------------------------------------------------------------------- #
# Single Operation Benchmarks
add_benchmark(apply)
add_bdd_benchmark(relprod)
add_benchmark(cnf)