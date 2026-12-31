# a mesh's pool offset travels in DrawData::vbIndex, never in the args'
# baseVertex
crowy_declare_spike(VertexPullSpike
    TEST render
SOURCES
    VertexPullSpike.cpp
DEPENDS
    Crowy::SampleRenderApp
)

# position invariance between the depth prepass and the opaque pass that tests
# Equal against it
crowy_declare_spike(PrepassEqualSpike
    TEST render
SOURCES
    PrepassEqualSpike.cpp
DEPENDS
    Crowy::SampleRenderApp
)

crowy_declare_spike(TexturedSpike
    TEST render
SOURCES
    TexturedSpike.cpp
DEPENDS
    Crowy::SampleRenderApp
)
