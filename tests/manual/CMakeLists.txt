include_directories(
    ${gwenview_SOURCE_DIR}
    )

# SlideContainer
set(slidecontainertest_SRCS
    slidecontainertest.cpp
    )

add_executable(slidecontainertest ${slidecontainertest_SRCS})
add_dependencies(buildtests slidecontainertest)
ecm_mark_as_test(slidecontainertest)

target_link_libraries(slidecontainertest
    Qt::Test
    gwenviewlib)

# imageloadbench
set(imageloadbench_SRCS
    imageloadbench.cpp
    )

add_executable(imageloadbench ${imageloadbench_SRCS})
add_dependencies(buildtests imageloadbench)
ecm_mark_as_test(imageloadbench)

target_link_libraries(imageloadbench
    Qt::Test
    gwenviewlib)

# thumbnailgen
set(thumbnailgen_SRCS
    thumbnailgen.cpp
    ../auto/testutils.cpp # FIXME: Move testutils.cpp to test/
    )

add_executable(thumbnailgen ${thumbnailgen_SRCS})
add_dependencies(buildtests thumbnailgen)
ecm_mark_as_test(thumbnailgen)

target_link_libraries(thumbnailgen
    Qt::Test
    gwenviewlib)

# Manual rendered-state capture harness. It is run by scripts/capture-video-wall.sh,
# not by CTest, because it requires fixture and output directory arguments.
add_executable(videowallcapture videowallcapture.cpp)
add_dependencies(buildtests videowallcapture)
ecm_mark_as_test(videowallcapture)
target_link_libraries(videowallcapture
    Qt::Test
    gwenview_app)

# Brings Sort mode into a state worth a screenshot; run by scripts/capture-sort.sh.
add_executable(sortmodecapture sortmodecapture.cpp)
add_dependencies(buildtests sortmodecapture)
ecm_mark_as_test(sortmodecapture)
target_link_libraries(sortmodecapture
    Qt::Test
    gwenview_app)

# Folder-navigation stall probe, run by scripts/measure-navigation.sh.
add_executable(wallnavstall wallnavstall.cpp)
add_dependencies(buildtests wallnavstall)
ecm_mark_as_test(wallnavstall)
target_link_libraries(wallnavstall
    gwenview_app)
