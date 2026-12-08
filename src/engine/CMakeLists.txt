# SPDX-License-Identifier: AGPL-3.0-or-later

add_library(daw_engine STATIC
    ChannelStrip.cpp
    Graph.cpp
    GraphRenderer.cpp
    LevelRamp.cpp
    ProcessingOrder.cpp
    RenderPlan.cpp
    SoloBus.cpp)

# Engine headers are included with their folder, e.g. "engine/Graph.h".
target_include_directories(daw_engine PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(daw_engine PRIVATE daw_warnings)
