option(
    NATIVE_OPTIMIZATION
    "Optimize Release build for current CPU"
    OFF
)

if (NATIVE_OPTIMIZATION)
    add_compile_options(
        $<$<CONFIG:Release>:-march=native>
        $<$<CONFIG:Release>:-mtune=native>
        $<$<CONFIG:Release>:-flto>
    )
endif()