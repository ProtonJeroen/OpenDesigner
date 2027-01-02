cmake_minimum_required(VERSION 3.21)
project(OpenDesigner VERSION 0.5.7 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

# The application version has exactly one authoritative definition: the project()
# version above, which is also the CMake/CPack package metadata version. It is
# exported to the C++ sources as a generated header (src/ApplicationVersion.h.in)
# so Qt's application metadata, the window title, the About dialog and the
# diagnostic snapshot manifest cannot drift from it. include_directories() is
# used rather than a per-target call because every target in this file — the
# application, the GUI test executables and the debug inspector — compiles
# sources that read the header.
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ApplicationVersion.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/ApplicationVersion.h
    @ONLY)
include_directories(${CMAKE_CURRENT_BINARY_DIR}/generated)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets)

# Some Fedora Open CASCADE packages export TKIVtk and TKIVtkDraw targets
# whose interfaces reference VTK::CommonCore and VTK::IOImage.
# Define those imported VTK targets before loading the OCCT config.
# Other OCCT distributions (e.g. Ubuntu) do not require VTK.
find_package(VTK QUIET COMPONENTS CommonCore IOImage)
# Rendering backend selection (v0.5.8 W2c.1). Open CASCADE builds two mutually
# exclusive visualization toolkits from the same OpenGl package: TKOpenGl (desktop
# GL, X11/GLX windows) and TKOpenGles (OpenGL ES + EGL). A native Wayland QWindow
# has no X11 handle, so only the EGL-capable toolkit can render into it, and Qt
# 6.4+ always creates an OpenGL ES context on Wayland. The two toolkits export
# the same C++ symbols with different GL header lineages, so exactly one is
# linked and the choice is made at build time, never switched at runtime.
option(OPENDESIGNER_ENABLE_NATIVE_WAYLAND
       "Render through Qt's OpenGL ES/EGL stack and link TKOpenGles instead of TKOpenGl" OFF)

find_package(OpenCASCADE REQUIRED)
find_package(LibArchive REQUIRED)

# Open CASCADE kernel policy (see docs/OCCT_KERNEL_POLICY.md):
#   minimum supported version  = 7.9.3  (older kernels are unsupported)
#   pinned reference kernel    = 7.9.3  (the kernel the regression matrix is certified on)
#   newer versions             = accepted by CMake, but reported as not officially validated
# The version is read from the package metadata and cross-checked against the
# OCC_VERSION_COMPLETE macro in Standard_Version.hxx, which the C++ sources print
# in test output and in the debug model manifest: headers that disagree with the
# package metadata would let the build certify against the wrong kernel. A package
# that reports no version, or headers that disagree with the package metadata, is
# refused instead of silently accepted.
set(OPENDESIGNER_OCCT_MINIMUM_VERSION 7.9.3)
set(OPENDESIGNER_OCCT_REFERENCE_VERSION 7.9.3)

set(OPENDESIGNER_OCCT_PACKAGE_VERSION "")
if(DEFINED OpenCASCADE_VERSION)
    set(OPENDESIGNER_OCCT_PACKAGE_VERSION "${OpenCASCADE_VERSION}")
elseif(DEFINED OpenCASCADE_MAJOR_VERSION AND DEFINED OpenCASCADE_MINOR_VERSION)
    # OpenCASCADEConfig.cmake from OCCT distributions exports the components
    # separately and does not always export a combined version variable.
    set(OPENDESIGNER_OCCT_PACKAGE_VERSION
        "${OpenCASCADE_MAJOR_VERSION}.${OpenCASCADE_MINOR_VERSION}.${OpenCASCADE_MAINTENANCE_VERSION}")
endif()

set(OPENDESIGNER_OCCT_HEADER_VERSION "")
if(DEFINED OpenCASCADE_INCLUDE_DIR AND EXISTS "${OpenCASCADE_INCLUDE_DIR}/Standard_Version.hxx")
    file(READ "${OpenCASCADE_INCLUDE_DIR}/Standard_Version.hxx" OPENDESIGNER_OCCT_VERSION_HEADER)
    string(REGEX MATCH "#define OCC_VERSION_COMPLETE \"([0-9]+\\.[0-9]+\\.[0-9]+)\""
        OPENDESIGNER_OCCT_VERSION_MATCH "${OPENDESIGNER_OCCT_VERSION_HEADER}")
    set(OPENDESIGNER_OCCT_HEADER_VERSION "${CMAKE_MATCH_1}")
endif()

if(NOT OPENDESIGNER_OCCT_HEADER_VERSION)
    message(FATAL_ERROR
        "Open CASCADE Technology was found at ${OpenCASCADE_DIR}, but its "
        "Standard_Version.hxx in ${OpenCASCADE_INCLUDE_DIR} does not report a "
        "version. OpenDesigner cannot verify the kernel it is building against, "
        "so the configuration is refused. Point the build at a complete OCCT "
        "installation, for example with -DOpenCASCADE_DIR=<prefix>/lib/cmake/opencascade "
        "or -DCMAKE_PREFIX_PATH=<OCCT 7.9.3 installation prefix>.")
endif()
if(OPENDESIGNER_OCCT_PACKAGE_VERSION AND
   NOT OPENDESIGNER_OCCT_PACKAGE_VERSION VERSION_EQUAL OPENDESIGNER_OCCT_HEADER_VERSION)
    message(FATAL_ERROR
        "Open CASCADE package metadata reports version ${OPENDESIGNER_OCCT_PACKAGE_VERSION} "
        "but the headers in ${OpenCASCADE_INCLUDE_DIR} report "
        "${OPENDESIGNER_OCCT_HEADER_VERSION}. Mixing OCCT installations would let the "
        "kernel-dependent geometry code disagree with the libraries it links, so the "
        "configuration is refused.")
endif()
if(OPENDESIGNER_OCCT_HEADER_VERSION VERSION_LESS OPENDESIGNER_OCCT_MINIMUM_VERSION)
    message(FATAL_ERROR
        "OpenDesigner requires Open CASCADE Technology ${OPENDESIGNER_OCCT_MINIMUM_VERSION} "
        "or newer. Detected version: ${OPENDESIGNER_OCCT_HEADER_VERSION} "
        "(${OpenCASCADE_DIR}). Versions below 7.9.3 are not supported: the shared B-Rep "
        "reconstruction, canonical cylindrical carrier merge and stacked seam release are "
        "certified only on OCCT 7.9.3 and newer. Provide a supported kernel with "
        "-DOpenCASCADE_DIR=<prefix>/lib/cmake/opencascade or "
        "-DCMAKE_PREFIX_PATH=<OCCT 7.9.3 prefix>; see docs/LOCAL_CI.md for a ready-made "
        "reference environment. On Ubuntu 24.04 the packaged libocct-*-dev "
        "packages are OCCT 7.6.3 and must not be used.")
endif()
if(NOT OPENDESIGNER_OCCT_HEADER_VERSION VERSION_EQUAL OPENDESIGNER_OCCT_REFERENCE_VERSION)
    message(WARNING
        "Open CASCADE Technology ${OPENDESIGNER_OCCT_HEADER_VERSION} is newer than the "
        "reference kernel ${OPENDESIGNER_OCCT_REFERENCE_VERSION}. It is above the minimum "
        "supported version, but it is not officially supported until the regression "
        "matrix has been run against it.")
endif()
message(STATUS
    "Open CASCADE Technology ${OPENDESIGNER_OCCT_HEADER_VERSION} "
    "(minimum ${OPENDESIGNER_OCCT_MINIMUM_VERSION}, reference "
    "${OPENDESIGNER_OCCT_REFERENCE_VERSION}) from ${OpenCASCADE_DIR}")

# Validate the kernel against the selected rendering backend before any target
# exists, so a mismatched OpenCASCADE_DIR fails with an actionable error instead
# of producing link or runtime failures. The kernel's own CMake package exports
# OpenCASCADE_WITH_GLES2 and an importable TKOpenGles target only when it was
# configured with USE_GLES2=ON.
if(OPENDESIGNER_ENABLE_NATIVE_WAYLAND)
    if(NOT OpenCASCADE_WITH_GLES2)
        message(FATAL_ERROR
            "OPENDESIGNER_ENABLE_NATIVE_WAYLAND requires an Open CASCADE kernel "
            "configured with USE_GLES2=ON: the kernel found in ${OpenCASCADE_DIR} "
            "reports OpenCASCADE_WITH_GLES2='${OpenCASCADE_WITH_GLES2}'. Point "
            "OpenCASCADE_DIR at the cmake directory of an EGL/GLES build of the "
            "pinned 7.9.3 kernel, for example "
            "-DOpenCASCADE_DIR=<egl-gles-prefix>/lib/cmake/opencascade.")
    endif()
    if(NOT TARGET TKOpenGles)
        message(FATAL_ERROR
            "OPENDESIGNER_ENABLE_NATIVE_WAYLAND links TKOpenGles, but the kernel "
            "found in ${OpenCASCADE_DIR} exports no importable TKOpenGles target. "
            "Rebuild the kernel with USE_GLES2=ON USE_XLIB=OFF USE_OPENGL=OFF, the "
            "egl-gles profile of ci/occt-dependency.sh.")
    endif()
    set(OPENDESIGNER_RENDER_TOOLKIT TKOpenGles)
else()
    set(OPENDESIGNER_RENDER_TOOLKIT TKOpenGl)
endif()
message(STATUS
    "Rendering toolkit: ${OPENDESIGNER_RENDER_TOOLKIT} "
    "(native Wayland EGL/GLES backend: ${OPENDESIGNER_ENABLE_NATIVE_WAYLAND})")

if(OPENDESIGNER_ENABLE_NATIVE_WAYLAND)
    # Qt's OpenGLWidgets module hosts QOpenGLWidget, the only Qt surface that
    # owns a GL context and a multisample FBO for a child widget. EGL and GLESv2
    # are linked directly because the viewport calls EGL native entry points and
    # performs the raw gl* state restore itself.
    find_package(Qt6 REQUIRED COMPONENTS OpenGLWidgets)
    find_library(OPENDESIGNER_EGL_LIBRARY EGL)
    find_library(OPENDESIGNER_GLES2_LIBRARY GLESv2)
    if(NOT OPENDESIGNER_EGL_LIBRARY OR NOT OPENDESIGNER_GLES2_LIBRARY)
        message(FATAL_ERROR
            "OPENDESIGNER_ENABLE_NATIVE_WAYLAND needs the EGL and GLESv2 runtime "
            "libraries, but ${OPENDESIGNER_EGL_LIBRARY} / "
            "${OPENDESIGNER_GLES2_LIBRARY} were not found. Install the Qt6 "
            "OpenGL development packages for this platform.")
    endif()
    # HAVE_GLES2 selects the OpenGL ES header lineage in OpenGl_GlNative.hxx and
    # derives HAVE_EGL in OpenGl_GlFunctions.hxx; the application must compile
    # against the same lineage as the toolkit it links. HAVE_GLES2_EXT matches
    # the flag the kernel exported. OPENDESIGNER_NATIVE_WAYLAND is the single
    # source-level switch shared by the application and its tests.
    add_compile_definitions(
        OPENDESIGNER_NATIVE_WAYLAND=1 HAVE_GLES2 HAVE_GLES2_EXT)
endif()

add_library(OpenDesignerCommandPanels STATIC src/CommandPanelPositioner.cpp src/CommandPanelPositioner.h src/CommandPanelOverlay.cpp src/CommandPanelOverlay.h)
target_include_directories(OpenDesignerCommandPanels PUBLIC src)
target_link_libraries(OpenDesignerCommandPanels PUBLIC Qt6::Widgets)

add_executable(OpenDesigner
    src/main.cpp
    src/MainWindow.h src/MainWindow.cpp
    src/CadViewport.h src/CadViewport.cpp src/BooleanOperations.cpp
        src/BRepReconstruction.cpp src/MoveFaceGeometry.cpp src/MoveFaceGeometry.h src/MoveFace.cpp
        src/FaceOperations.cpp src/FaceTransformGeometry.cpp src/FaceTransformGeometry.h
        src/SelectionContext.cpp src/NativeDocument.h src/CommandLineEdit.h
)
target_include_directories(OpenDesigner PRIVATE ${OpenCASCADE_INCLUDE_DIR})

# Do not link every OCCT toolkit (Draw, STEP, VTK, etc.) for a basic viewer.
# Use only the libraries required by our current modeling and display code.
add_library(OpenDesignerBRepTopology STATIC src/BRepTopology.cpp src/BRepTopology.h)
target_include_directories(OpenDesignerBRepTopology PUBLIC src ${OpenCASCADE_INCLUDE_DIR})
target_link_libraries(OpenDesignerBRepTopology PUBLIC Qt6::Core TKBRep TKTopAlgo TKGeomBase TKG3d TKG2d TKMath TKernel)
add_library(OpenDesignerBRepCertification STATIC src/BRepCertification.cpp src/BRepCertification.h src/BRepMeasurement.cpp src/BRepMeasurement.h src/BRepInvariantSupport.cpp)
target_link_libraries(OpenDesignerBRepCertification PUBLIC OpenDesignerBRepTopology TKBO TKBool TKGeomAlgo)
set(OPENDESIGNER_LIBRARIES
    OpenDesignerBRepCertification
    OpenDesignerBRepTopology
    Qt6::Widgets
    TKHLR
    ${OPENDESIGNER_RENDER_TOOLKIT}
    TKV3d
    TKService
    TKBRep
    TKPrim
    TKTopAlgo
    TKBO
    TKBool
    TKGeomBase
    TKGeomAlgo
    TKOffset
    TKFeat
    TKShHealing
    TKMesh
    TKLCAF
    TKXCAF
    TKBinXCAF
    TKG3d
    TKG2d
    TKMath
    TKernel
)
if(OPENDESIGNER_ENABLE_NATIVE_WAYLAND)
    # The Qt widget base class and the EGL/GLES C entry points the adopt
    # sequence calls directly. Both are resolved from the system, so no
    # library path is baked in.
    list(APPEND OPENDESIGNER_LIBRARIES
        Qt6::OpenGLWidgets
        "${OPENDESIGNER_EGL_LIBRARY}"
        "${OPENDESIGNER_GLES2_LIBRARY}")
endif()
add_library(OpenDesignerConstruction STATIC src/ReferenceGeometry.cpp src/ReferenceGeometry.h src/SketchDisplayBounds.cpp src/SketchDisplayBounds.h src/ConstructionGeometry.cpp src/ConstructionGeometry.h src/SketchGeometry.cpp src/SketchGeometry.h src/SketchSpline.cpp src/SketchSnapping.cpp src/SketchSnapping.h src/SketchOverdraw.cpp src/SketchOverdraw.h src/SketchConstruction.cpp src/SketchConstruction.h src/SketchProjection.cpp src/SketchProjection.h)
target_sources(OpenDesignerConstruction PRIVATE src/SketchCurveOperations.cpp src/SketchCurveOperations.h
    src/SketchProfileValidation.cpp src/SketchProfileValidation.h
    src/SketchProfileBuilder.cpp src/SketchProfileBuilder.h
    src/SketchProfileExtrusion.cpp src/SketchProfileExtrusion.h src/BooleanGeometry.h
    src/SketchProfileSweep.h src/SketchProfileRevolution.cpp src/SketchProfileRevolution.h)
target_include_directories(OpenDesignerConstruction PUBLIC src ${OpenCASCADE_INCLUDE_DIR})
target_link_libraries(OpenDesignerConstruction PUBLIC ${OPENDESIGNER_LIBRARIES})
add_library(OpenDesignerDeleteFaceGeometry STATIC src/DeleteFaceGeometry.cpp src/DeleteFaceGeometry.h
    src/PlanarFaceDeletion.cpp src/PlanarFaceDeletion.h)
target_include_directories(OpenDesignerDeleteFaceGeometry PUBLIC src ${OpenCASCADE_INCLUDE_DIR})
target_link_libraries(OpenDesignerDeleteFaceGeometry PUBLIC ${OPENDESIGNER_LIBRARIES})
add_library(OpenDesignerCylindricalMoveGeometry STATIC src/CylindricalMoveGeometry.cpp
    src/CylindricalMoveGeometry.h src/BRepReconstruction.cpp src/MoveFaceGeometry.cpp src/BRepInvariantExtrusion.cpp)
target_include_directories(OpenDesignerCylindricalMoveGeometry PUBLIC src ${OpenCASCADE_INCLUDE_DIR})
# Headless geometry: existing reconstruction/helpers use QString internally,
# but neither the API nor this target depends on Qt Widgets or OCCT visualization.
target_link_libraries(OpenDesignerCylindricalMoveGeometry PUBLIC
    OpenDesignerBRepCertification Qt6::Core TKBRep TKPrim TKTopAlgo TKBO TKBool TKGeomBase TKGeomAlgo
    TKShHealing TKOffset TKFeat TKG3d TKG2d TKMath TKernel)
target_link_libraries(OpenDesignerDeleteFaceGeometry PUBLIC OpenDesignerCylindricalMoveGeometry)
add_library(OpenDesignerDebug STATIC src/DebugModel.cpp src/DebugModel.h)
target_include_directories(OpenDesignerDebug PUBLIC src ${OpenCASCADE_INCLUDE_DIR})
target_link_libraries(OpenDesignerDebug PUBLIC ${OPENDESIGNER_LIBRARIES} LibArchive::LibArchive)
add_executable(OpenDesignerDebugModel tools/DebugModelInspector.cpp)
target_link_libraries(OpenDesignerDebugModel PRIVATE OpenDesignerDebug)
target_link_libraries(OpenDesigner PRIVATE ${OPENDESIGNER_LIBRARIES})
if(WIN32)
    set_target_properties(OpenDesigner PROPERTIES WIN32_EXECUTABLE TRUE)
endif()
install(TARGETS OpenDesigner RUNTIME DESTINATION bin)

# These integration tests need an X11/OpenGL display (or xvfb-run on Linux).
option(OPENDESIGNER_BUILD_TESTS "Build viewport pull regression tests" OFF)
if(OPENDESIGNER_BUILD_TESTS)
    enable_testing()
    # Isolated architecture experiment; no production routing.
    add_executable(OpenDesignerSurfaceIntersectionExperiment tests/SurfaceIntersectionExperiment.cpp)
    target_link_libraries(OpenDesignerSurfaceIntersectionExperiment PRIVATE OpenDesignerCylindricalMoveGeometry)
    add_test(NAME surface-intersection-experiment COMMAND OpenDesignerSurfaceIntersectionExperiment)
    set_tests_properties(surface-intersection-experiment PROPERTIES TIMEOUT 120)
    add_executable(OpenDesignerSplineMoveTests tests/SplineMoveFaceTest.cpp)
    target_link_libraries(OpenDesignerSplineMoveTests PRIVATE OpenDesignerCylindricalMoveGeometry)
    add_test(NAME spline-move-face-geometry COMMAND OpenDesignerSplineMoveTests)
    set_tests_properties(spline-move-face-geometry PROPERTIES TIMEOUT 120)
    add_executable(OpenDesignerInvariantSplineTests tests/InvariantSplineSupportTest.cpp)
    target_link_libraries(OpenDesignerInvariantSplineTests PRIVATE OpenDesignerCylindricalMoveGeometry)
    add_test(NAME invariant-spline-support-correspondence COMMAND OpenDesignerInvariantSplineTests)
    set_tests_properties(invariant-spline-support-correspondence PROPERTIES TIMEOUT 60)
    add_executable(OpenDesignerSplineMeasurementTests tests/SplineMeasurementTest.cpp)
    target_link_libraries(OpenDesignerSplineMeasurementTests PRIVATE OpenDesignerCylindricalMoveGeometry TKFeat)
    add_test(NAME spline-geometric-certification COMMAND OpenDesignerSplineMeasurementTests)
    set_tests_properties(spline-geometric-certification PROPERTIES TIMEOUT 60)
    add_executable(OpenDesignerObroundMoveTests tests/ObroundMoveFaceTest.cpp)
    target_link_libraries(OpenDesignerObroundMoveTests PRIVATE OpenDesignerCylindricalMoveGeometry)
    add_test(NAME obround-move-face-geometry COMMAND OpenDesignerObroundMoveTests)
    set_tests_properties(obround-move-face-geometry PROPERTIES TIMEOUT 60)
    add_executable(OpenDesignerEllipticalMoveTests tests/EllipticalMoveFaceTest.cpp)
    target_link_libraries(OpenDesignerEllipticalMoveTests PRIVATE OpenDesignerCylindricalMoveGeometry)
    add_test(NAME elliptical-move-face-geometry COMMAND OpenDesignerEllipticalMoveTests)
    set_tests_properties(elliptical-move-face-geometry PROPERTIES TIMEOUT 60)
    # F2.1 isolated experiment: never linked into production modeling. It needs
    # Boost.Multiprecision headers, which the CI image does not install; it is
    # registered only when they are available.
    find_path(OPENDESIGNER_EXPERIMENT_BOOST_INCLUDE_DIR boost/multiprecision/cpp_int.hpp)
    if(OPENDESIGNER_EXPERIMENT_BOOST_INCLUDE_DIR)
        add_executable(OpenDesignerSectionVerifierExperiment
            tests/experimental/SectionVerifier.cpp tests/experimental/SectionEvidenceConsumer.cpp tests/experimental/SectionVerifierTest.cpp tests/experimental/SectionMetamorphicTest.cpp tests/experimental/SectionCapCorrespondence.cpp tests/experimental/SectionCapCorrespondenceTest.cpp tests/experimental/SectionPrismVerifier.cpp tests/experimental/SectionPrismVerifierTest.cpp tests/experimental/SectionFaceDomain.cpp tests/experimental/SectionPrismDomains.cpp tests/experimental/SectionPrismDomainsTest.cpp)
        set_target_properties(OpenDesignerSectionVerifierExperiment PROPERTIES AUTOMOC OFF)
        target_include_directories(OpenDesignerSectionVerifierExperiment PRIVATE ${OpenCASCADE_INCLUDE_DIR} ${OPENDESIGNER_EXPERIMENT_BOOST_INCLUDE_DIR})
        target_link_libraries(OpenDesignerSectionVerifierExperiment PRIVATE TKPrim TKBRep TKTopAlgo TKGeomBase TKG3d TKG2d TKMath TKernel)
        add_test(NAME experimental-whole-section-lines COMMAND OpenDesignerSectionVerifierExperiment)
        set_tests_properties(experimental-whole-section-lines PROPERTIES TIMEOUT 30)
    else()
        message(STATUS "Boost.Multiprecision headers not found: experimental-whole-section-lines is not built.")
    endif()
    add_executable(OpenDesignerBRepCertificationTests tests/BRepCertificationTest.cpp)
    target_link_libraries(OpenDesignerBRepCertificationTests PRIVATE OpenDesignerCylindricalMoveGeometry Qt6::Gui)
    add_test(NAME brep-certification-correspondence COMMAND OpenDesignerBRepCertificationTests)
    set_tests_properties(brep-certification-correspondence PROPERTIES TIMEOUT 60)
    add_executable(OpenDesignerCylindricalMoveTests tests/CylindricalMoveGeometryTest.cpp)
    target_link_libraries(OpenDesignerCylindricalMoveTests PRIVATE OpenDesignerCylindricalMoveGeometry TKFeat)
    add_test(NAME cylindrical-move-geometry COMMAND OpenDesignerCylindricalMoveTests)
    add_test(NAME cylindrical-repeated-boss-imported COMMAND OpenDesignerCylindricalMoveTests --repeated-boss-detail)
    set_tests_properties(cylindrical-repeated-boss-imported PROPERTIES TIMEOUT 120)
    add_test(NAME cylindrical-repeated-boss-geometry COMMAND OpenDesignerCylindricalMoveTests --repeated-boss)
    set_tests_properties(cylindrical-repeated-boss-geometry PROPERTIES TIMEOUT 180)
    add_test(NAME cylindrical-open-notch-geometry COMMAND OpenDesignerCylindricalMoveTests --notch)
    set_tests_properties(cylindrical-open-notch-geometry PROPERTIES TIMEOUT 120)
    add_test(NAME cylindrical-pull-gap-geometry COMMAND OpenDesignerCylindricalMoveTests --pull-gaps)
    set_tests_properties(cylindrical-pull-gap-geometry PROPERTIES TIMEOUT 180)
    add_test(NAME cylindrical-radius-geometry COMMAND OpenDesignerCylindricalMoveTests --radius)
    set_tests_properties(cylindrical-radius-geometry PROPERTIES TIMEOUT 120)
    add_test(NAME cylindrical-hole-recognition COMMAND OpenDesignerCylindricalMoveTests --recognition)
    add_test(NAME cylindrical-hole-split-supports COMMAND OpenDesignerCylindricalMoveTests --split-supports)
    add_test(NAME cylindrical-hole-volume-scope COMMAND OpenDesignerCylindricalMoveTests --volume-scope)
    add_test(NAME cylindrical-planar-rim-contract COMMAND OpenDesignerCylindricalMoveTests --rim-contract)
    set_tests_properties(cylindrical-planar-rim-contract PROPERTIES TIMEOUT 120)
    add_test(NAME cylindrical-hole-resize COMMAND OpenDesignerCylindricalMoveTests --hole-resize)
    set_tests_properties(cylindrical-hole-resize PROPERTIES TIMEOUT 180)
    add_test(NAME cylindrical-hole-move COMMAND OpenDesignerCylindricalMoveTests --hole-move)
    set_tests_properties(cylindrical-hole-move PROPERTIES TIMEOUT 180)
    add_test(NAME cylindrical-independent-features COMMAND OpenDesignerCylindricalMoveTests --independent)
    add_test(NAME cylindrical-boundary-follow-up-geometry COMMAND OpenDesignerCylindricalMoveTests --boundary)
    add_test(NAME local-neighborhood-move-geometry COMMAND OpenDesignerCylindricalMoveTests --local)
    set_tests_properties(local-neighborhood-move-geometry PROPERTIES TIMEOUT 120)
    set_tests_properties(cylindrical-boundary-follow-up-geometry PROPERTIES TIMEOUT 120)
    set_tests_properties(cylindrical-independent-features PROPERTIES TIMEOUT 120)
    set_tests_properties(cylindrical-move-geometry PROPERTIES TIMEOUT 120)
    add_executable(OpenDesignerSketchExtendTests tests/SketchExtendTest.cpp)
    target_link_libraries(OpenDesignerSketchExtendTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-extend-geometry COMMAND OpenDesignerSketchExtendTests)
    set_tests_properties(sketch-extend-geometry PROPERTIES TIMEOUT 60)
    add_executable(OpenDesignerSketchTrimTests tests/SketchTrimTest.cpp)
    target_link_libraries(OpenDesignerSketchTrimTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-trim-geometry COMMAND OpenDesignerSketchTrimTests)
    set_tests_properties(sketch-trim-geometry PROPERTIES TIMEOUT 60)
    add_executable(OpenDesignerSketchCurveOperationsTests tests/SketchCurveOperationsTest.cpp)
    target_link_libraries(OpenDesignerSketchCurveOperationsTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-curve-operations COMMAND OpenDesignerSketchCurveOperationsTests)
    set_tests_properties(sketch-curve-operations PROPERTIES TIMEOUT 60)
    add_executable(OpenDesignerSketchSplineTests tests/SketchSplineTest.cpp src/NativeDocument.cpp src/BRepReconstruction.cpp)
    target_link_libraries(OpenDesignerSketchSplineTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-spline-geometry COMMAND OpenDesignerSketchSplineTests)
    add_executable(OpenDesignerProfileRevolutionTests tests/SketchProfileRevolutionTest.cpp src/BRepReconstruction.cpp)
    target_link_libraries(OpenDesignerProfileRevolutionTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-profile-revolution COMMAND OpenDesignerProfileRevolutionTests)
    add_executable(OpenDesignerProfileExtrusionTests tests/SketchProfileExtrusionTest.cpp src/BRepReconstruction.cpp)
    target_link_libraries(OpenDesignerProfileExtrusionTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-profile-extrusion COMMAND OpenDesignerProfileExtrusionTests)
    add_executable(OpenDesignerProfileBuilderTests tests/SketchProfileBuilderTest.cpp)
    target_link_libraries(OpenDesignerProfileBuilderTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-profile-wire-face-construction COMMAND OpenDesignerProfileBuilderTests)
    add_executable(OpenDesignerProfileValidationTests tests/SketchProfileValidationTest.cpp)
    target_link_libraries(OpenDesignerProfileValidationTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-closed-profile-validation COMMAND OpenDesignerProfileValidationTests)
    add_executable(OpenDesignerSketchBoundsTests tests/SketchDisplayBoundsTest.cpp)
    target_link_libraries(OpenDesignerSketchBoundsTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-display-bounds COMMAND OpenDesignerSketchBoundsTests)
    add_executable(OpenDesignerSketchEllipseTests tests/SketchEllipseTest.cpp src/NativeDocument.cpp)
    target_link_libraries(OpenDesignerSketchEllipseTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-ellipse-foundation COMMAND OpenDesignerSketchEllipseTests)
    add_executable(OpenDesignerEllipseSnappingTests tests/SketchEllipseSnappingTest.cpp)
    target_link_libraries(OpenDesignerEllipseSnappingTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-ellipse-snapping COMMAND OpenDesignerEllipseSnappingTests)
    add_executable(OpenDesignerCommandPanelTests tests/CommandPanelPositionerTest.cpp)
    target_link_libraries(OpenDesignerCommandPanelTests PRIVATE OpenDesignerCommandPanels)
    add_test(NAME command-panel-positioning COMMAND OpenDesignerCommandPanelTests)
    add_test(NAME command-panel-positioning-hidpi COMMAND OpenDesignerCommandPanelTests)
    set_tests_properties(command-panel-positioning-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
    # These tests assert native keyboard focus. Other GUI processes on the same
    # desktop can steal it and delay WM placement; isolate that shared resource.
    set_tests_properties(command-panel-positioning command-panel-positioning-hidpi PROPERTIES RUN_SERIAL TRUE)
    # Qt 6.11's offscreen backend provides configurable, asynchronous QScreens.
    # Keep the production minimum Qt version unchanged; no private Qt API needed.
    if(Qt6Widgets_VERSION VERSION_GREATER_EQUAL 6.11)
        add_executable(OpenDesignerCommandPanelCrossScreenTests tests/CommandPanelCrossScreenTest.cpp)
        target_link_libraries(OpenDesignerCommandPanelCrossScreenTests PRIVATE OpenDesignerCommandPanels)
        add_test(NAME command-panel-cross-screen COMMAND OpenDesignerCommandPanelCrossScreenTests)
        set_tests_properties(command-panel-cross-screen PROPERTIES TIMEOUT 60 ENVIRONMENT
            "QT_QPA_PLATFORM=offscreen:configfile=${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/command-panel-screens/screens.json;QT_QPA_OFFSCREEN_NO_GLX=1;QT_SCREEN_SCALE_FACTORS=s100=1\\;s125=1.25\\;s150=1.5\\;s200=2;QT_SCALE_FACTOR=1")
    else()
        # Only this actual target condition can attest intentional inactivity.
        set(OPENDESIGNER_QUALITY_CROSS_SCREEN_INACTIVE TRUE)
    endif()
    add_executable(OpenDesignerSketchProjectionTests tests/SketchProjectionTest.cpp src/NativeDocument.cpp)
    target_link_libraries(OpenDesignerSketchProjectionTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-projection-geometry COMMAND OpenDesignerSketchProjectionTests)
    add_executable(OpenDesignerCircularProjectionTests tests/SketchCircularProjectionTest.cpp src/NativeDocument.cpp)
    target_link_libraries(OpenDesignerCircularProjectionTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-circular-projection COMMAND OpenDesignerCircularProjectionTests)
    add_executable(OpenDesignerEllipticalProjectionTests tests/SketchEllipticalProjectionTest.cpp src/NativeDocument.cpp)
    target_link_libraries(OpenDesignerEllipticalProjectionTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-elliptical-projection COMMAND OpenDesignerEllipticalProjectionTests)
    add_executable(OpenDesignerFaceProjectionTests tests/SketchFaceProjectionTest.cpp src/NativeDocument.cpp)
    target_link_libraries(OpenDesignerFaceProjectionTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-face-projection COMMAND OpenDesignerFaceProjectionTests)
    add_executable(OpenDesignerCylinderSilhouetteTests tests/SketchCylinderSilhouetteTest.cpp src/NativeDocument.cpp)
    target_link_libraries(OpenDesignerCylinderSilhouetteTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-cylinder-silhouettes COMMAND OpenDesignerCylinderSilhouetteTests)
    add_executable(OpenDesignerSketchPointTests tests/SketchPointTest.cpp src/NativeDocument.cpp)
    target_link_libraries(OpenDesignerSketchPointTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-construction-points COMMAND OpenDesignerSketchPointTests)
    add_executable(OpenDesignerSketchConstructionTests tests/SketchConstructionTest.cpp src/NativeDocument.cpp)
    target_link_libraries(OpenDesignerSketchConstructionTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-construction-geometry COMMAND OpenDesignerSketchConstructionTests)
    add_executable(OpenDesignerAdvancedOverdrawTests tests/SketchAdvancedOverdrawTest.cpp src/NativeDocument.cpp)
    target_link_libraries(OpenDesignerAdvancedOverdrawTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-advanced-overdraw-geometry COMMAND OpenDesignerAdvancedOverdrawTests)
    set_tests_properties(sketch-advanced-overdraw-geometry PROPERTIES TIMEOUT 60)
    add_executable(OpenDesignerOverdrawTests tests/SketchOverdrawTest.cpp src/NativeDocument.cpp)
    target_link_libraries(OpenDesignerOverdrawTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-overdraw-geometry COMMAND OpenDesignerOverdrawTests)
    add_executable(OpenDesignerSketchSnappingTests tests/SketchSnappingTest.cpp)
    target_link_libraries(OpenDesignerSketchSnappingTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-snapping COMMAND OpenDesignerSketchSnappingTests)
    add_executable(OpenDesignerSketchTests tests/SketchGeometryTest.cpp src/NativeDocument.cpp)
    target_link_libraries(OpenDesignerSketchTests PRIVATE OpenDesignerConstruction)
    add_test(NAME sketch-geometry-storage COMMAND OpenDesignerSketchTests)
    set_tests_properties(sketch-geometry-storage PROPERTIES TIMEOUT 60)
    add_executable(OpenDesignerReferenceGeometryTests tests/ReferenceGeometryTest.cpp)
    target_link_libraries(OpenDesignerReferenceGeometryTests PRIVATE OpenDesignerConstruction)
    add_test(NAME reference-geometry COMMAND OpenDesignerReferenceGeometryTests)
    add_executable(OpenDesignerConstructionTests tests/ConstructionGeometryTest.cpp)
    target_link_libraries(OpenDesignerConstructionTests PRIVATE OpenDesignerConstruction)
    add_test(NAME construction-geometry COMMAND OpenDesignerConstructionTests)
    add_executable(OpenDesignerNativeDocumentTests tests/NativeDocumentTest.cpp src/NativeDocument.cpp)
    target_include_directories(OpenDesignerNativeDocumentTests PRIVATE src ${OpenCASCADE_INCLUDE_DIR})
    target_link_libraries(OpenDesignerNativeDocumentTests PRIVATE OpenDesignerConstruction)
    add_test(NAME native-document-roundtrip COMMAND OpenDesignerNativeDocumentTests)
    set_tests_properties(native-document-roundtrip PROPERTIES TIMEOUT 60)

    add_executable(OpenDesignerPullTests
        tests/CadViewportPullTest.cpp
        src/CadViewport.h src/CadViewport.cpp src/BooleanOperations.cpp
    src/BRepReconstruction.cpp src/MoveFaceGeometry.cpp src/MoveFaceGeometry.h src/MoveFace.cpp src/FaceOperations.cpp src/FaceTransformGeometry.cpp src/FaceTransformGeometry.h src/SelectionContext.cpp
    )
    target_include_directories(OpenDesignerPullTests PRIVATE src ${OpenCASCADE_INCLUDE_DIR})
    target_link_libraries(OpenDesignerPullTests PRIVATE ${OPENDESIGNER_LIBRARIES})
    add_test(NAME primitive-pull COMMAND OpenDesignerPullTests)
    add_test(NAME cylindrical-face-pull COMMAND OpenDesignerPullTests --cylindrical-face)
    add_test(NAME cylindrical-hole-resize-pull COMMAND OpenDesignerPullTests --hole-resize-pull)
    set_tests_properties(cylindrical-hole-resize-pull PROPERTIES TIMEOUT 120)
    add_test(NAME boundary-pull-gaps COMMAND OpenDesignerPullTests --boundary-gaps)
    set_tests_properties(boundary-pull-gaps PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    add_test(NAME trimmed-boss-pull COMMAND OpenDesignerPullTests --trimmed-boss-pull)
    set_tests_properties(trimmed-boss-pull PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    add_test(NAME native-document-pull COMMAND OpenDesignerPullTests --native-pull)
    add_test(NAME cone-pull COMMAND OpenDesignerPullTests --cone)
    add_test(NAME command-sessions COMMAND OpenDesignerPullTests --sessions)
    add_test(NAME rotation-pivot COMMAND OpenDesignerPullTests --rotation)
    add_test(NAME gizmo-center COMMAND OpenDesignerPullTests --gizmo)
    add_executable(OpenDesignerBooleanTests
        tests/BooleanOperationsTest.cpp
        src/MainWindow.h src/MainWindow.cpp
        src/CadViewport.h src/CadViewport.cpp src/BooleanOperations.cpp
        src/BRepReconstruction.cpp src/MoveFaceGeometry.cpp src/MoveFaceGeometry.h src/MoveFace.cpp
        src/FaceOperations.cpp src/FaceTransformGeometry.cpp src/FaceTransformGeometry.h
        src/SelectionContext.cpp
    )
    target_include_directories(OpenDesignerBooleanTests PRIVATE src ${OpenCASCADE_INCLUDE_DIR})
    target_compile_definitions(OpenDesignerBooleanTests PRIVATE OPENDESIGNER_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    target_link_libraries(OpenDesignerBooleanTests PRIVATE ${OPENDESIGNER_LIBRARIES})
    add_test(NAME boolean-operations COMMAND OpenDesignerBooleanTests)
    set_tests_properties(primitive-pull cylindrical-face-pull native-document-pull cone-pull gizmo-center command-sessions PROPERTIES TIMEOUT 60)
    # rotation-pivot used 97% of the shared 60 s ceiling on CI (58.35 s green, 60.03 s
    # timeout on a slower runner), so it keeps its own budget instead of the group.
    set_tests_properties(rotation-pivot PROPERTIES TIMEOUT 120)
    add_executable(OpenDesignerMoveFaceTests
        tests/MoveFaceTest.cpp tests/CylindricalMoveFaceSessionTest.cpp src/MainWindow.h src/MainWindow.cpp
        src/CadViewport.h src/CadViewport.cpp src/BooleanOperations.cpp
        src/MoveFace.cpp src/FaceOperations.cpp src/FaceTransformGeometry.cpp
        src/FaceTransformGeometry.h src/SelectionContext.cpp src/MoveFaceGeometry.h src/BRepReconstruction.cpp src/MoveFaceGeometry.cpp)
    target_include_directories(OpenDesignerMoveFaceTests PRIVATE src ${OpenCASCADE_INCLUDE_DIR})
    target_compile_definitions(OpenDesignerMoveFaceTests PRIVATE OPENDESIGNER_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    target_link_libraries(OpenDesignerMoveFaceTests PRIVATE ${OPENDESIGNER_LIBRARIES})
    add_test(NAME face-history-persistence COMMAND OpenDesignerMoveFaceTests --history-persistence)
    set_tests_properties(face-history-persistence PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    add_test(NAME move-face COMMAND OpenDesignerMoveFaceTests)
    add_test(NAME move-face-numeric-input COMMAND OpenDesignerMoveFaceTests --numeric-input)
    set_tests_properties(move-face-numeric-input PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    # The keyboard leg sends QKeyEvent at the viewport, which is what a compositor
    # does, and relies on the native Wayland key routing in CadViewport::eventFilter.
    # That route is compiled out of the X11 build, where the compositor owns the focus
    # and a test process cannot claim it, so the leg is registered only in the
    # native Wayland build.
    if(OPENDESIGNER_ENABLE_NATIVE_WAYLAND)
        add_test(NAME move-face-keyboard-input COMMAND OpenDesignerMoveFaceTests --keyboard-input)
        set_tests_properties(move-face-keyboard-input PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    endif()
    add_test(NAME move-face-preview-reuse COMMAND OpenDesignerMoveFaceTests --preview-reuse)
    set_tests_properties(move-face-preview-reuse PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    add_test(NAME move-face-startup-validation COMMAND OpenDesignerMoveFaceTests --startup-validation)
    set_tests_properties(move-face-startup-validation PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    add_test(NAME spline-move-face-session COMMAND OpenDesignerMoveFaceTests --spline)
    set_tests_properties(spline-move-face-session PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    add_test(NAME move-face-spline-correspondence-reuse COMMAND OpenDesignerMoveFaceTests --spline-correspondence-reuse)
    set_tests_properties(move-face-spline-correspondence-reuse PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    add_test(NAME move-face-correspondence-scope COMMAND OpenDesignerMoveFaceTests --correspondence-scope)
    set_tests_properties(move-face-correspondence-scope PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    add_test(NAME move-face-revolve-tube-source-independence COMMAND OpenDesignerMoveFaceTests --revolve-tube-source-independence)
    set_tests_properties(move-face-revolve-tube-source-independence PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    add_test(NAME move-face-planar-frame-handedness COMMAND OpenDesignerMoveFaceTests --planar-frame-handedness)
    set_tests_properties(move-face-planar-frame-handedness PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    add_test(NAME move-face-stacked-cylindrical-carrier COMMAND OpenDesignerMoveFaceTests --stacked-cylindrical-carrier)
    set_tests_properties(move-face-stacked-cylindrical-carrier PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    add_test(NAME obround-move-face-session COMMAND OpenDesignerMoveFaceTests --obround)
    set_tests_properties(obround-move-face-session PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    add_test(NAME move-face-geometry COMMAND OpenDesignerMoveFaceTests --geometry)
    add_test(NAME elliptical-move-face-session COMMAND OpenDesignerMoveFaceTests --elliptical)
    set_tests_properties(move-face-geometry PROPERTIES TIMEOUT 60)
    set_tests_properties(elliptical-move-face-session PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    add_test(NAME sloped-planar-opening-move COMMAND OpenDesignerMoveFaceTests --sloped-plane)
    set_tests_properties(sloped-planar-opening-move PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    add_test(NAME cylindrical-rotated-rim COMMAND OpenDesignerMoveFaceTests --rotated-hole)
    set_tests_properties(cylindrical-rotated-rim PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    add_test(NAME cylindrical-open-notch-sessions COMMAND OpenDesignerMoveFaceTests --open-notch)
    set_tests_properties(cylindrical-open-notch-sessions PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    # Dedicated process: an OCCT signal must fail only this regression, not a
    # combined in-process session suite. Optional CLI path replays the private ODC.
    add_test(NAME move-face-crash03112026 COMMAND OpenDesignerMoveFaceTests --crash-planar)
    set_tests_properties(move-face-crash03112026 PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    add_test(NAME cylindrical-move-face-sessions COMMAND OpenDesignerMoveFaceTests --cylindrical)
    add_test(NAME cylindrical-move-face-recognition COMMAND OpenDesignerMoveFaceTests --cylindrical-document)
    add_test(NAME cylindrical-move-face-boundary COMMAND OpenDesignerMoveFaceTests --cylindrical-boundary)
    set_tests_properties(cylindrical-move-face-boundary PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    set_tests_properties(cylindrical-move-face-recognition PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    add_test(NAME cylindrical-move-face-sessions-hidpi COMMAND OpenDesignerMoveFaceTests --cylindrical)
    set_tests_properties(cylindrical-move-face-sessions cylindrical-move-face-sessions-hidpi PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    set_tests_properties(cylindrical-move-face-sessions-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
    add_executable(OpenDesignerSelectionContextTests
        tests/SelectionContextTest.cpp tests/DeletePartSessionTest.cpp tests/ActivePartSessionTest.cpp tests/ProfileExtrusionSessionTest.cpp tests/ProfileRevolutionSessionTest.cpp tests/SketchDisplayBoundsSessionTest.cpp tests/WorkplaneRenderingTest.cpp tests/NativeDocumentSessionTest.cpp tests/ConstructionSessionTest.cpp tests/SketchSessionTest.cpp tests/SketchTrimSessionTest.cpp tests/SketchExtendSessionTest.cpp tests/SketchDrawingTest.cpp tests/SketchOrthogonalLineTest.cpp tests/SketchOverdrawSessionTest.cpp tests/SketchConstructionSessionTest.cpp tests/SketchReleaseSessionTest.cpp tests/SketchPointSessionTest.cpp tests/SketchEllipseSessionTest.cpp tests/SketchAdvancedCurveSessionTest.cpp tests/SketchEllipseDrawingTest.cpp tests/CommandPanelSessionTest.cpp tests/SketchProjectionSessionTest.cpp tests/WorkplaneReferenceSessionTest.cpp tests/CommandSessionInvariantTest.cpp src/MainWindow.h src/MainWindow.cpp
        src/CadViewport.h src/CadViewport.cpp src/BooleanOperations.cpp
        src/MoveFace.cpp src/FaceOperations.cpp src/FaceTransformGeometry.cpp
        src/FaceTransformGeometry.h src/SelectionContext.cpp src/MoveFaceGeometry.h src/BRepReconstruction.cpp src/MoveFaceGeometry.cpp)
    target_include_directories(OpenDesignerSelectionContextTests PRIVATE src ${OpenCASCADE_INCLUDE_DIR})
    target_link_libraries(OpenDesignerSelectionContextTests PRIVATE ${OPENDESIGNER_LIBRARIES})
    add_test(NAME delete-part-sessions COMMAND OpenDesignerSelectionContextTests --delete-parts)
    set_tests_properties(delete-part-sessions PROPERTIES TIMEOUT 120)
    add_test(NAME active-part-sessions COMMAND OpenDesignerSelectionContextTests --active-part)
    set_tests_properties(active-part-sessions PROPERTIES TIMEOUT 120)
    add_test(NAME profile-revolution-sessions COMMAND OpenDesignerSelectionContextTests --revolution)
    add_test(NAME profile-revolution-sessions-hidpi COMMAND OpenDesignerSelectionContextTests --revolution)
    set_tests_properties(profile-revolution-sessions profile-revolution-sessions-hidpi PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    set_tests_properties(profile-revolution-sessions-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
    add_test(NAME profile-extrusion-sessions COMMAND OpenDesignerSelectionContextTests --extrusion)
    add_test(NAME profile-extrusion-sessions-hidpi COMMAND OpenDesignerSelectionContextTests --extrusion)
    set_tests_properties(profile-extrusion-sessions-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
    # W3d: the compositor-level keystroke route for the Extrude distance field.
    # CadViewport::eventFilter forwards keys sent at the window only in the
    # native Wayland build, so the leg is registered only there.
    if(OPENDESIGNER_ENABLE_NATIVE_WAYLAND)
        add_test(NAME profile-extrusion-keyboard-input COMMAND OpenDesignerSelectionContextTests --extrusion-keyboard)
        set_tests_properties(profile-extrusion-keyboard-input PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    endif()
    add_test(NAME selection-contours COMMAND OpenDesignerSelectionContextTests --contours)
    add_test(NAME automatic-selection COMMAND OpenDesignerSelectionContextTests --automatic-selection)
    add_test(NAME automatic-selection-hidpi COMMAND OpenDesignerSelectionContextTests --automatic-selection)
    set_tests_properties(automatic-selection automatic-selection-hidpi PROPERTIES TIMEOUT 90 RUN_SERIAL TRUE)
    set_tests_properties(automatic-selection-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
    add_test(NAME selection-context COMMAND OpenDesignerSelectionContextTests)
    add_test(NAME command-session-invariants COMMAND OpenDesignerSelectionContextTests --session-invariants)
    set_tests_properties(command-session-invariants PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    add_test(NAME native-document-sessions COMMAND OpenDesignerSelectionContextTests --documents)
    add_test(NAME native-partless-documents COMMAND OpenDesignerSelectionContextTests --partless)
    set_tests_properties(native-partless-documents PROPERTIES TIMEOUT 120)
    add_test(NAME workplane-rendering COMMAND OpenDesignerSelectionContextTests --workplane-rendering)
    add_test(NAME workplane-rendering-hidpi COMMAND OpenDesignerSelectionContextTests --workplane-rendering)
    set_tests_properties(workplane-rendering workplane-rendering-hidpi PROPERTIES TIMEOUT 180)
    set_tests_properties(workplane-rendering-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
    add_test(NAME sketch-display-bounds-sessions COMMAND OpenDesignerSelectionContextTests --display-bounds)
    add_test(NAME sketch-display-bounds-sessions-hidpi COMMAND OpenDesignerSelectionContextTests --display-bounds)
    set_tests_properties(sketch-display-bounds-sessions sketch-display-bounds-sessions-hidpi PROPERTIES TIMEOUT 120)
    set_tests_properties(sketch-display-bounds-sessions-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
    add_test(NAME sketch-extend-sessions COMMAND OpenDesignerSelectionContextTests --extend)
    add_test(NAME sketch-extend-sessions-hidpi COMMAND OpenDesignerSelectionContextTests --extend)
    set_tests_properties(sketch-extend-sessions sketch-extend-sessions-hidpi PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    set_tests_properties(sketch-extend-sessions-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
    add_test(NAME sketch-curve-workflows COMMAND OpenDesignerSelectionContextTests --curve-workflows)
    add_test(NAME sketch-curve-workflows-hidpi COMMAND OpenDesignerSelectionContextTests --curve-workflows)
    set_tests_properties(sketch-curve-workflows sketch-curve-workflows-hidpi PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    set_tests_properties(sketch-curve-workflows-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
    add_test(NAME sketch-trim-sessions COMMAND OpenDesignerSelectionContextTests --trim)
    add_test(NAME sketch-trim-sessions-hidpi COMMAND OpenDesignerSelectionContextTests --trim)
    set_tests_properties(sketch-trim-sessions sketch-trim-sessions-hidpi PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    set_tests_properties(sketch-trim-sessions-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
    add_test(NAME sketch-sessions COMMAND OpenDesignerSelectionContextTests --sketch)
    add_test(NAME sketch-point-sessions COMMAND OpenDesignerSelectionContextTests --sketch-points)
    add_test(NAME sketch-advanced-curve-sessions COMMAND OpenDesignerSelectionContextTests --advanced-curves)
    add_test(NAME sketch-advanced-curve-sessions-hidpi COMMAND OpenDesignerSelectionContextTests --advanced-curves)
    set_tests_properties(sketch-advanced-curve-sessions sketch-advanced-curve-sessions-hidpi PROPERTIES TIMEOUT 120)
    set_tests_properties(sketch-advanced-curve-sessions-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
    add_test(NAME sketch-ellipse-sessions COMMAND OpenDesignerSelectionContextTests --ellipses)
    add_test(NAME sketch-ellipse-sessions-hidpi COMMAND OpenDesignerSelectionContextTests --ellipses)
    add_test(NAME sketch-ellipse-drawing COMMAND OpenDesignerSelectionContextTests --ellipse-drawing)
    add_test(NAME sketch-ellipse-drawing-hidpi COMMAND OpenDesignerSelectionContextTests --ellipse-drawing)
    set_tests_properties(sketch-ellipse-drawing sketch-ellipse-drawing-hidpi PROPERTIES TIMEOUT 180)
    set_tests_properties(sketch-ellipse-drawing-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
    set_tests_properties(sketch-ellipse-sessions sketch-ellipse-sessions-hidpi PROPERTIES TIMEOUT 120)
    set_tests_properties(sketch-ellipse-sessions-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
    add_test(NAME sketch-projection-sessions COMMAND OpenDesignerSelectionContextTests --projection)
    add_test(NAME sketch-projection-sessions-hidpi COMMAND OpenDesignerSelectionContextTests --projection)
    set_tests_properties(sketch-projection-sessions sketch-projection-sessions-hidpi PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    set_tests_properties(sketch-projection-sessions-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
    add_test(NAME command-panel-sessions COMMAND OpenDesignerSelectionContextTests --command-panels)
    set_tests_properties(command-panel-sessions PROPERTIES TIMEOUT 120)
    set_tests_properties(sketch-point-sessions PROPERTIES TIMEOUT 120)
    add_test(NAME sketch-orthogonal-lines COMMAND OpenDesignerSelectionContextTests --orthogonal-lines)
    add_test(NAME sketch-orthogonal-lines-hidpi COMMAND OpenDesignerSelectionContextTests --orthogonal-lines)
    set_tests_properties(sketch-orthogonal-lines sketch-orthogonal-lines-hidpi PROPERTIES TIMEOUT 120)
    set_tests_properties(sketch-orthogonal-lines-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
    add_test(NAME sketch-drawing COMMAND OpenDesignerSelectionContextTests --drawing)
    add_test(NAME sketch-arc-direction COMMAND OpenDesignerSelectionContextTests --arc-direction)
    add_test(NAME sketch-overdraw-traversal COMMAND OpenDesignerSelectionContextTests --overdraw-traversal)
    set_tests_properties(sketch-arc-direction sketch-overdraw-traversal PROPERTIES TIMEOUT 120)
    add_test(NAME sketch-overdraw-sessions COMMAND OpenDesignerSelectionContextTests --overdraw)
    add_test(NAME sketch-construction-sessions COMMAND OpenDesignerSelectionContextTests --sketch-construction)
    add_test(NAME sketch-axes-workplane-presets COMMAND OpenDesignerSelectionContextTests --sketch-release)
    set_tests_properties(sketch-axes-workplane-presets PROPERTIES TIMEOUT 120)
    set_tests_properties(sketch-construction-sessions PROPERTIES TIMEOUT 120)
    set_tests_properties(sketch-overdraw-sessions PROPERTIES TIMEOUT 120)
    set_tests_properties(sketch-drawing PROPERTIES TIMEOUT 120)
    set_tests_properties(sketch-sessions PROPERTIES TIMEOUT 120)
    add_test(NAME workplane-reference-sessions COMMAND OpenDesignerSelectionContextTests --workplane-references)
    add_test(NAME workplane-reference-sessions-hidpi COMMAND OpenDesignerSelectionContextTests --workplane-references)
    set_tests_properties(workplane-reference-sessions workplane-reference-sessions-hidpi PROPERTIES TIMEOUT 180)
    set_tests_properties(workplane-reference-sessions-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
    # v0.5.4 Show/Hide Workplanes and Move Face by Points.
    add_test(NAME workplane-visibility-sessions COMMAND OpenDesignerSelectionContextTests --workplane-visibility)
    add_test(NAME workplane-visibility-sessions-hidpi COMMAND OpenDesignerSelectionContextTests --workplane-visibility)
    add_test(NAME move-face-by-points-sessions COMMAND OpenDesignerSelectionContextTests --move-by-points)
    add_test(NAME move-face-by-points-sessions-hidpi COMMAND OpenDesignerSelectionContextTests --move-by-points)
    set_tests_properties(workplane-visibility-sessions workplane-visibility-sessions-hidpi move-face-by-points-sessions move-face-by-points-sessions-hidpi PROPERTIES TIMEOUT 180)
    set_tests_properties(workplane-visibility-sessions-hidpi move-face-by-points-sessions-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
    add_test(NAME construction-sessions COMMAND OpenDesignerSelectionContextTests --construction)
    set_tests_properties(construction-sessions PROPERTIES TIMEOUT 120)
    set_tests_properties(native-document-sessions PROPERTIES TIMEOUT 120)
    add_executable(OpenDesignerFaceTransformTests tests/FaceTransformTest.cpp src/FaceTransformGeometry.cpp
        src/BRepReconstruction.cpp src/MoveFaceGeometry.cpp)
    target_include_directories(OpenDesignerFaceTransformTests PRIVATE src ${OpenCASCADE_INCLUDE_DIR})
    target_compile_definitions(OpenDesignerFaceTransformTests PRIVATE OPENDESIGNER_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    target_link_libraries(OpenDesignerFaceTransformTests PRIVATE OpenDesignerCylindricalMoveGeometry ${OPENDESIGNER_LIBRARIES})
    add_test(NAME face-transform-geometry COMMAND OpenDesignerFaceTransformTests)
    set_tests_properties(boolean-operations move-face selection-context face-transform-geometry PROPERTIES TIMEOUT 120)
endif()

if(OPENDESIGNER_BUILD_TESTS)
    add_executable(OpenDesignerDeleteFaceTests
        tests/DeleteFaceTest.cpp src/MainWindow.cpp src/CadViewport.cpp src/BooleanOperations.cpp
        src/BRepReconstruction.cpp src/MoveFaceGeometry.cpp src/MoveFace.cpp
        src/FaceOperations.cpp src/FaceTransformGeometry.cpp src/SelectionContext.cpp)
    target_include_directories(OpenDesignerDeleteFaceTests PRIVATE src ${OpenCASCADE_INCLUDE_DIR})
    target_compile_definitions(OpenDesignerDeleteFaceTests PRIVATE OPENDESIGNER_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    target_link_libraries(OpenDesignerDeleteFaceTests PRIVATE ${OPENDESIGNER_LIBRARIES})
    add_test(NAME delete-sloped-opening COMMAND OpenDesignerDeleteFaceTests --sloped-opening)
    set_tests_properties(delete-sloped-opening PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    add_test(NAME delete-boundary-cylindrical-geometry COMMAND OpenDesignerDeleteFaceTests --boundary-geometry)
    add_test(NAME delete-boundary-cylindrical-session COMMAND OpenDesignerDeleteFaceTests --boundary-session)
    set_tests_properties(delete-boundary-cylindrical-geometry delete-boundary-cylindrical-session PROPERTIES TIMEOUT 180)
    set_tests_properties(delete-boundary-cylindrical-session PROPERTIES RUN_SERIAL TRUE)
    add_test(NAME delete-face-geometry COMMAND OpenDesignerDeleteFaceTests --geometry)
    add_test(NAME delete-face-session COMMAND OpenDesignerDeleteFaceTests)
    set_tests_properties(delete-face-geometry delete-face-session PROPERTIES TIMEOUT 120)
    add_executable(OpenDesignerDebugModelTests tests/DebugModelTest.cpp
        src/MainWindow.cpp src/CadViewport.cpp src/BooleanOperations.cpp
        src/BRepReconstruction.cpp src/MoveFaceGeometry.cpp src/MoveFace.cpp
        src/FaceOperations.cpp src/FaceTransformGeometry.cpp src/SelectionContext.cpp)
    target_include_directories(OpenDesignerDebugModelTests PRIVATE src ${OpenCASCADE_INCLUDE_DIR})
    target_link_libraries(OpenDesignerDebugModelTests PRIVATE OpenDesignerDebug)
    add_dependencies(OpenDesignerDebugModelTests OpenDesignerDebugModel)
    add_test(NAME debug-model-export COMMAND OpenDesignerDebugModelTests)
    set_tests_properties(debug-model-export PROPERTIES TIMEOUT 120)
endif()

# Keep document snapshot capture linked wherever the viewport is exercised.
foreach(viewport_target OpenDesigner OpenDesignerPullTests OpenDesignerBooleanTests OpenDesignerMoveFaceTests OpenDesignerSelectionContextTests OpenDesignerDebugModelTests OpenDesignerDeleteFaceTests)
    if(TARGET ${viewport_target})
        target_sources(${viewport_target} PRIVATE src/EdgeBlendOperations.cpp src/DebugExport.cpp src/DeleteFace.cpp src/ModelingErrors.cpp src/NativeDocument.cpp src/ConstructionTools.cpp src/ReferencePicking.cpp src/ConstructionPanel.cpp src/SketchTools.cpp src/SketchTrimTools.cpp src/SketchExtendTools.cpp src/SketchCurveEditor.cpp src/SketchDrawing.cpp src/SketchEllipseDrawing.cpp src/SketchDrawingPanel.cpp src/SketchOverdrawTools.cpp src/SketchOverdrawPanel.cpp src/SketchConstructionTools.cpp src/SketchConstructionPanel.cpp src/SketchProjectionTools.cpp src/SketchProjectionPanel.cpp src/SketchProfileExtrusionTools.cpp src/SketchProfileRevolutionTools.cpp)
        target_link_libraries(${viewport_target} PRIVATE OpenDesignerCylindricalMoveGeometry OpenDesignerDeleteFaceGeometry OpenDesignerDebug OpenDesignerConstruction OpenDesignerCommandPanels)
    endif()
endforeach()
install(TARGETS OpenDesignerDebugModel RUNTIME DESTINATION bin)

add_library(OpenDesignerEdgeBlends STATIC src/FilletGeometry.cpp src/ChamferGeometry.cpp src/EdgeBlendFeatures.cpp src/FaceTransformGeometry.cpp)
target_link_libraries(OpenDesignerEdgeBlends PUBLIC OpenDesignerCylindricalMoveGeometry TKFillet)
if(OPENDESIGNER_BUILD_TESTS)
    foreach(blend Fillet Chamfer)
        add_executable(OpenDesigner${blend}Tests tests/${blend}GeometryTest.cpp)
        target_link_libraries(OpenDesigner${blend}Tests PRIVATE OpenDesignerEdgeBlends)
        add_test(NAME ${blend}-geometry COMMAND OpenDesigner${blend}Tests)
    endforeach()
    add_test(NAME circular-fillet-geometry COMMAND OpenDesignerFilletTests --circular)
    set_tests_properties(circular-fillet-geometry PROPERTIES TIMEOUT 90)
endif()

foreach(viewport_target OpenDesigner OpenDesignerPullTests OpenDesignerBooleanTests OpenDesignerMoveFaceTests OpenDesignerSelectionContextTests OpenDesignerDebugModelTests OpenDesignerDeleteFaceTests)
    if(TARGET ${viewport_target})
        target_link_libraries(${viewport_target} PRIVATE OpenDesignerEdgeBlends)
    endif()
endforeach()

if(OPENDESIGNER_BUILD_TESTS)
    target_sources(OpenDesignerSelectionContextTests PRIVATE tests/EdgeBlendSessionTest.cpp)
    add_test(NAME direct-modeling-recovery COMMAND OpenDesignerSelectionContextTests --direct-modeling-recovery)
    set_tests_properties(direct-modeling-recovery PROPERTIES TIMEOUT 120)
    # Synthetic fixture saved to and reopened from a temporary .odc. A private
    # document is probed only when OPENDESIGNER_PRIVATE_FIXTURE is set at run time.
    add_test(NAME direct-modeling-recovery-document COMMAND OpenDesignerSelectionContextTests --regression-document)
    set_tests_properties(direct-modeling-recovery-document PROPERTIES TIMEOUT 180)
    add_test(NAME edge-blend-sessions COMMAND OpenDesignerSelectionContextTests --edge-blends)
    set_tests_properties(edge-blend-sessions PROPERTIES TIMEOUT 120)
endif()

if(OPENDESIGNER_BUILD_TESTS)
    add_executable(OpenDesignerEdgeBlendFeatureTests tests/EdgeBlendFeatureTest.cpp)
    target_link_libraries(OpenDesignerEdgeBlendFeatureTests PRIVATE OpenDesignerEdgeBlends OpenDesignerDeleteFaceGeometry)
    add_test(NAME edge-blend-features COMMAND OpenDesignerEdgeBlendFeatureTests)
    add_test(NAME brep-support-topology COMMAND OpenDesignerEdgeBlendFeatureTests --topology)
    set_tests_properties(edge-blend-features PROPERTIES TIMEOUT 90)
    add_executable(OpenDesignerConicalBlendTests tests/ConicalEdgeBlendTest.cpp)
    target_link_libraries(OpenDesignerConicalBlendTests PRIVATE OpenDesignerEdgeBlends)
    add_test(NAME conical-edge-blends COMMAND OpenDesignerConicalBlendTests)
    set_tests_properties(conical-edge-blends PROPERTIES TIMEOUT 120)
endif()

if(OPENDESIGNER_BUILD_TESTS)
    add_test(NAME edge-blend-feature-sessions COMMAND OpenDesignerSelectionContextTests --edge-blend-features)
    set_tests_properties(edge-blend-feature-sessions PROPERTIES TIMEOUT 120)
endif()

# v0.5.7 source-independence regression matrix. Each scenario leg is registered
# separately so a single creation route failing is reportable on its own. The
# -hidpi legs repeat the same scenario at QT_SCALE_FACTOR=2. TIMEOUT budgets come
# from measured wall-clock on this worktree (OCCT 7.9.x, DISPLAY=:0): the slowest
# leg is extrusions at 12.6 s standard and 15.4 s HiDPI, persistence 3.5 s and
# refusals 1.9 s; budgets are 60 s / 30 s, i.e. 4x the measured worst case,
# matching the budgets used by the neighbouring geometry legs.
if(OPENDESIGNER_BUILD_TESTS)
    target_sources(OpenDesignerSelectionContextTests PRIVATE tests/SourceIndependenceTest.cpp)
    add_test(NAME source-independence-primitives COMMAND OpenDesignerSelectionContextTests --si-primitives)
    add_test(NAME source-independence-primitives-hidpi COMMAND OpenDesignerSelectionContextTests --si-primitives)
    add_test(NAME source-independence-extrusions COMMAND OpenDesignerSelectionContextTests --si-extrusions)
    add_test(NAME source-independence-extrusions-hidpi COMMAND OpenDesignerSelectionContextTests --si-extrusions)
    add_test(NAME source-independence-blends COMMAND OpenDesignerSelectionContextTests --si-blends)
    add_test(NAME source-independence-blends-hidpi COMMAND OpenDesignerSelectionContextTests --si-blends)
    add_test(NAME source-independence-revolutions COMMAND OpenDesignerSelectionContextTests --si-revolutions)
    add_test(NAME source-independence-revolutions-hidpi COMMAND OpenDesignerSelectionContextTests --si-revolutions)
    add_test(NAME source-independence-booleans COMMAND OpenDesignerSelectionContextTests --si-booleans)
    add_test(NAME source-independence-booleans-hidpi COMMAND OpenDesignerSelectionContextTests --si-booleans)
    add_test(NAME source-independence-persistence COMMAND OpenDesignerSelectionContextTests --si-persistence)
    add_test(NAME source-independence-persistence-hidpi COMMAND OpenDesignerSelectionContextTests --si-persistence)
    add_test(NAME source-independence-transforms COMMAND OpenDesignerSelectionContextTests --si-transforms)
    add_test(NAME source-independence-transforms-hidpi COMMAND OpenDesignerSelectionContextTests --si-transforms)
    add_test(NAME source-independence-refusals COMMAND OpenDesignerSelectionContextTests --si-refusals)
    add_test(NAME source-independence-refusals-hidpi COMMAND OpenDesignerSelectionContextTests --si-refusals)
    set_tests_properties(source-independence-primitives source-independence-primitives-hidpi source-independence-extrusions source-independence-extrusions-hidpi source-independence-blends source-independence-blends-hidpi source-independence-revolutions source-independence-revolutions-hidpi source-independence-booleans source-independence-booleans-hidpi source-independence-transforms source-independence-transforms-hidpi PROPERTIES TIMEOUT 60)
    set_tests_properties(source-independence-persistence source-independence-refusals PROPERTIES TIMEOUT 30)
    # The HiDPI legs now paint the whole device-pixel framebuffer (2286x1720 at
    # QT_SCALE_FACTOR=2) instead of the quarter-frame the pre-fix logical-size
    # declaration produced: source-independence-extrusions-hidpi measured 46.9s
    # on CI against a 27.7s baseline, so the bounds calibrated against the
    # defective render are exceeded under -j2 contention. The bound covers the
    # corrected render; the assertions themselves are unchanged.
    set_tests_properties(source-independence-primitives-hidpi source-independence-extrusions-hidpi source-independence-blends-hidpi source-independence-revolutions-hidpi source-independence-booleans-hidpi source-independence-transforms-hidpi PROPERTIES TIMEOUT 120)
    set_tests_properties(source-independence-persistence-hidpi source-independence-refusals-hidpi PROPERTIES TIMEOUT 60)
    set_tests_properties(source-independence-primitives-hidpi source-independence-extrusions-hidpi source-independence-blends-hidpi source-independence-revolutions-hidpi source-independence-booleans-hidpi source-independence-persistence-hidpi source-independence-transforms-hidpi source-independence-refusals-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
endif()

# D2 HiDPI viewport regression (docs/CROSS_SCREEN_HIDPI.md). The OCCT neutral
# window must be declared in device pixels (logical size x devicePixelRatio);
# the -hidpi legs run the same assertions at QT_SCALE_FACTOR=2, where the
# original defect confined the model to the lower-left quarter of the drawable.
# The pure conversion leg covers the fractional ratios 1.0/1.25/1.5/1.75/2.0 in
# one process, because Qt 6.11 has no per-window device pixel ratio setter.
#
# Reading the real on-screen framebuffer cannot be a CI assertion: under xvfb
# QScreen::grabWindow() returns a 0x0 image (verified on this worktree) and Qt
# Wayland winId() is not an X11 window (src/main.cpp), while V3d_View::ToPixMap
# renders into an offscreen buffer of the requested size and therefore never
# exposes a declared-size versus drawable-size mismatch. The physical leg is
# therefore opt-in and self-skipping.
option(OPENDESIGNER_ENABLE_HIDPI_FRAMEBUFFER_TEST "Run the physical HiDPI on-screen framebuffer regression (needs a real desktop session)" OFF)
if(OPENDESIGNER_BUILD_TESTS)
    target_sources(OpenDesignerSelectionContextTests PRIVATE tests/ViewportPixelScalingTest.cpp)
    add_test(NAME viewport-pixel-scaling-window COMMAND OpenDesignerSelectionContextTests --pixel-scaling-window)
    add_test(NAME viewport-pixel-scaling-window-hidpi COMMAND OpenDesignerSelectionContextTests --pixel-scaling-window)
    add_test(NAME viewport-pixel-scaling-conversions COMMAND OpenDesignerSelectionContextTests --pixel-scaling-conversions)
    add_test(NAME viewport-pixel-scaling-projection COMMAND OpenDesignerSelectionContextTests --pixel-scaling-projection)
    add_test(NAME viewport-pixel-scaling-projection-hidpi COMMAND OpenDesignerSelectionContextTests --pixel-scaling-projection)
    add_test(NAME viewport-pixel-scaling-picking COMMAND OpenDesignerSelectionContextTests --pixel-scaling-picking)
    add_test(NAME viewport-pixel-scaling-picking-hidpi COMMAND OpenDesignerSelectionContextTests --pixel-scaling-picking)
    add_test(NAME viewport-pixel-scaling-resize COMMAND OpenDesignerSelectionContextTests --pixel-scaling-resize)
    add_test(NAME viewport-pixel-scaling-resize-hidpi COMMAND OpenDesignerSelectionContextTests --pixel-scaling-resize)
    set_tests_properties(viewport-pixel-scaling-window viewport-pixel-scaling-window-hidpi viewport-pixel-scaling-conversions PROPERTIES TIMEOUT 60)
    set_tests_properties(viewport-pixel-scaling-projection viewport-pixel-scaling-projection-hidpi viewport-pixel-scaling-picking viewport-pixel-scaling-picking-hidpi viewport-pixel-scaling-resize viewport-pixel-scaling-resize-hidpi PROPERTIES TIMEOUT 90)
    set_tests_properties(viewport-pixel-scaling-window-hidpi viewport-pixel-scaling-projection-hidpi viewport-pixel-scaling-picking-hidpi viewport-pixel-scaling-resize-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2" RUN_SERIAL TRUE)
    # Normal window-close lifecycle: three full create/render/pick/hide/show/destroy
    # cycles. The native Wayland teardown is otherwise only source-verified, because
    # stopping a GUI probe with SIGTERM never runs the destructors.
    add_test(NAME window-close-lifecycle COMMAND OpenDesignerSelectionContextTests --window-close-lifecycle)
    set_tests_properties(window-close-lifecycle PROPERTIES TIMEOUT 90)
    # The opt-in gate exists because the X11 grabWindow route needs a real desktop
    # session. The native Wayland build reads Qt's own widget framebuffer instead,
    # which works under a headless compositor, so it is always registered there.
    if(OPENDESIGNER_ENABLE_HIDPI_FRAMEBUFFER_TEST OR OPENDESIGNER_ENABLE_NATIVE_WAYLAND)
        add_test(NAME viewport-pixel-scaling-framebuffer COMMAND OpenDesignerSelectionContextTests --pixel-scaling-framebuffer)
        set_tests_properties(viewport-pixel-scaling-framebuffer PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    endif()
endif()

# B5 Rotate Face reference-axis regression (docs/ROTATE_FACE.md). The -hidpi legs
# repeat the same scenarios at QT_SCALE_FACTOR=2 so the fractional logical to
# device pixel aim of PR #85 is exercised on the reference-axis picker as well.
# Each aim is swept over the device pixels around the projected reference because
# OCCT edge sensitivity is a sub-millimetre band on the reference kernel OCCT 7.9.3,
# which is what both CI and the native Fedora build run; the budgets cover that sweep
# at both scales.
if(OPENDESIGNER_BUILD_TESTS)
    target_sources(OpenDesignerSelectionContextTests PRIVATE tests/RotateFaceReferenceAxisTest.cpp)
    add_test(NAME rotate-face-references COMMAND OpenDesignerSelectionContextTests --rotate-face-references)
    add_test(NAME rotate-face-references-hidpi COMMAND OpenDesignerSelectionContextTests --rotate-face-references)
    add_test(NAME rotate-face-refusals COMMAND OpenDesignerSelectionContextTests --rotate-face-refusals)
    add_test(NAME rotate-face-refusals-hidpi COMMAND OpenDesignerSelectionContextTests --rotate-face-refusals)
    add_test(NAME rotate-face-part-edges COMMAND OpenDesignerSelectionContextTests --rotate-face-part-edges)
    add_test(NAME rotate-face-part-edges-hidpi COMMAND OpenDesignerSelectionContextTests --rotate-face-part-edges)
    add_test(NAME rotate-face-sessions COMMAND OpenDesignerSelectionContextTests --rotate-face-sessions)
    add_test(NAME rotate-face-sessions-hidpi COMMAND OpenDesignerSelectionContextTests --rotate-face-sessions)
    add_test(NAME rotate-face-pixel-aim COMMAND OpenDesignerSelectionContextTests --rotate-face-pixel-aim)
    add_test(NAME rotate-face-pixel-aim-hidpi COMMAND OpenDesignerSelectionContextTests --rotate-face-pixel-aim)
    add_test(NAME rotate-face-placed-part COMMAND OpenDesignerSelectionContextTests --rotate-face-placed-part)
    add_test(NAME rotate-face-placed-part-hidpi COMMAND OpenDesignerSelectionContextTests --rotate-face-placed-part)
    set_tests_properties(rotate-face-references rotate-face-refusals rotate-face-part-edges rotate-face-sessions rotate-face-pixel-aim rotate-face-placed-part PROPERTIES TIMEOUT 120)
    set_tests_properties(rotate-face-references-hidpi rotate-face-refusals-hidpi rotate-face-part-edges-hidpi rotate-face-sessions-hidpi rotate-face-pixel-aim-hidpi rotate-face-placed-part-hidpi PROPERTIES TIMEOUT 180 ENVIRONMENT "QT_SCALE_FACTOR=2" RUN_SERIAL TRUE)
endif()

# Isolated F2.9G.2 sweep-clearance experiment; no production routing or eligibility.
if(OPENDESIGNER_BUILD_TESTS)
    add_executable(OpenDesignerSweepClearanceExperiment tests/experimental/PlanarSweepClearanceExperiment.cpp)
    set_target_properties(OpenDesignerSweepClearanceExperiment PROPERTIES AUTOMOC OFF)
    target_include_directories(OpenDesignerSweepClearanceExperiment PRIVATE tests/experimental)
    target_link_libraries(OpenDesignerSweepClearanceExperiment PRIVATE OpenDesignerCylindricalMoveGeometry)
    # Not registered with CTest: run directly. It exits non-zero while the
    # F2.9G.2 finding (false admissions on B-spline-carried Faces) stands.
endif()

# Isolated F2.7A shadow experiment; never linked into application acceptance.
if(OPENDESIGNER_BUILD_TESTS)
    add_executable(OpenDesignerBoxShadowValidation tests/experimental/BoxShadowValidation.cpp)
    set_target_properties(OpenDesignerBoxShadowValidation PROPERTIES AUTOMOC OFF)
    target_link_libraries(OpenDesignerBoxShadowValidation PRIVATE OpenDesignerCylindricalMoveGeometry)
    add_test(NAME experimental-box-move-shadow-validation COMMAND OpenDesignerBoxShadowValidation)
    set_tests_properties(experimental-box-move-shadow-validation PROPERTIES TIMEOUT 120)
endif()

# F2.8A diagnostics only: release/default builds contain no shadow integration.
option(OPENDESIGNER_ENABLE_BOX_SHADOW "Build development-only Move Face Box observer" OFF)
if(OPENDESIGNER_ENABLE_BOX_SHADOW)
    add_library(OpenDesignerBoxShadowObservation STATIC tests/experimental/BoxShadowObservation.cpp)
    set_target_properties(OpenDesignerBoxShadowObservation PROPERTIES AUTOMOC OFF)
    target_include_directories(OpenDesignerBoxShadowObservation PUBLIC tests/experimental)
    target_link_libraries(OpenDesignerBoxShadowObservation PUBLIC OpenDesignerBRepCertification)
    target_compile_definitions(OpenDesignerBoxShadowObservation PUBLIC OPENDESIGNER_ENABLE_BOX_SHADOW)
    target_link_libraries(OpenDesignerCylindricalMoveGeometry PUBLIC OpenDesignerBoxShadowObservation)
    if(OPENDESIGNER_BUILD_TESTS)
        add_executable(OpenDesignerBoxShadowObservationTests tests/experimental/BoxShadowObservationTest.cpp)
        set_target_properties(OpenDesignerBoxShadowObservationTests PROPERTIES AUTOMOC OFF)
        target_link_libraries(OpenDesignerBoxShadowObservationTests PRIVATE OpenDesignerBoxShadowObservation)
        add_test(NAME box-shadow-observer-failures COMMAND OpenDesignerBoxShadowObservationTests)
        set_tests_properties(box-shadow-observer-failures PROPERTIES TIMEOUT 120)
        add_test(NAME move-face-box-shadow-observation COMMAND OpenDesignerMoveFaceTests --box-shadow-observation)
        set_tests_properties(move-face-box-shadow-observation PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    endif()
endif()

# Isolated F2.9B test mode; ordinary Move Face routing is unchanged.
if(OPENDESIGNER_BUILD_TESTS)
    add_test(NAME experimental-box-provisional-preview COMMAND OpenDesignerMoveFaceTests --box-provisional)
    set_tests_properties(experimental-box-provisional-preview PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
endif()

if(OPENDESIGNER_BUILD_TESTS)
    add_test(NAME move-face-provisional-box COMMAND OpenDesignerMoveFaceTests --interactive-provisional)
    set_tests_properties(move-face-provisional-box PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    add_test(NAME move-face-drag-initialization COMMAND OpenDesignerMoveFaceTests --drag-initialization)
    set_tests_properties(move-face-drag-initialization PROPERTIES TIMEOUT 240 RUN_SERIAL TRUE)
    add_test(NAME move-face-provisional-placement COMMAND OpenDesignerMoveFaceTests --provisional-placement)
    set_tests_properties(move-face-provisional-placement PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    add_test(NAME move-face-clear-sweep-provisional COMMAND OpenDesignerMoveFaceTests --clear-sweep-provisional)
    set_tests_properties(move-face-clear-sweep-provisional PROPERTIES TIMEOUT 300 RUN_SERIAL TRUE)
    add_test(NAME move-face-stacked-cylinder-unification COMMAND OpenDesignerMoveFaceTests --stacked-cylinder-unification)
    set_tests_properties(move-face-stacked-cylinder-unification PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    add_test(NAME move-face-stacked-cylinder-compatibility COMMAND OpenDesignerMoveFaceTests --stacked-cylinder-compatibility)
    add_test(NAME move-face-stacked-cylinder-compatibility-hidpi COMMAND OpenDesignerMoveFaceTests --stacked-cylinder-compatibility)
    # Measured locally on OCCT 7.9.3 under ctest: 1.04 s without scaling, 1.09 s with
    # QT_SCALE_FACTOR=2 (4.94 s / 4.11 s as standalone xvfb-run wall time). The budgets keep
    # the stacked-cylinder family ceiling (180 s) so the HiDPI twin is never below its non-HiDPI
    # twin nor below the sibling unification budget, which leaves the slower CI runner (Qt 6.4.2,
    # OCCT 7.9.3 reference kernel, canonical carrier merge enabled) ample margin.
    set_tests_properties(move-face-stacked-cylinder-compatibility move-face-stacked-cylinder-compatibility-hidpi PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    set_tests_properties(move-face-stacked-cylinder-compatibility-hidpi PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
endif()

# ---------------------------------------------------------------------------
# Test timeout policy (B0-F004).
#
# Every TIMEOUT above is calibrated for a native build. Instrumented builds run
# measurably slower: the Clang sanitizer route measured 4.55x the native duration
# on the four cylindrical regressions that timed out (cylindrical-move-geometry,
# cylindrical-open-notch-geometry, cylindrical-independent-features,
# cylindrical-move-face-boundary). A native-calibrated budget kills those tests
# during instrumentation, which looks like a regression but is not one.
#
# ctest --timeout does not override a per-test TIMEOUT property, so the policy is
# applied here at registration instead. Scale 1 leaves every budget exactly as
# written, so normal native and CI runs are unaffected; the sanitizer route configures
# with -DOPENDESIGNER_TEST_TIMEOUT_SCALE=5, which is the measured 4.55x rounded up.
# Budgets stay finite: this scales protection, it does not remove it.
# ---------------------------------------------------------------------------
if(OPENDESIGNER_BUILD_TESTS)
    set(OPENDESIGNER_TEST_TIMEOUT_SCALE "1" CACHE STRING
        "Multiplier applied to every registered test TIMEOUT (sanitizer builds use 5)")

    if(NOT OPENDESIGNER_TEST_TIMEOUT_SCALE MATCHES "^[1-9][0-9]*$")
        message(FATAL_ERROR
            "OPENDESIGNER_TEST_TIMEOUT_SCALE must be a positive integer, got "
            "'${OPENDESIGNER_TEST_TIMEOUT_SCALE}'")
    endif()

    if(NOT OPENDESIGNER_TEST_TIMEOUT_SCALE STREQUAL "1")
        get_property(opendesigner_registered_tests DIRECTORY PROPERTY TESTS)
        set(opendesigner_scaled_count 0)
        foreach(opendesigner_test IN LISTS opendesigner_registered_tests)
            get_property(opendesigner_timeout TEST "${opendesigner_test}" PROPERTY TIMEOUT)
            if(opendesigner_timeout MATCHES "^[1-9][0-9]*$")
                math(EXPR opendesigner_scaled_timeout
                     "${opendesigner_timeout} * ${OPENDESIGNER_TEST_TIMEOUT_SCALE}")
                set_tests_properties("${opendesigner_test}"
                                     PROPERTIES TIMEOUT ${opendesigner_scaled_timeout})
                math(EXPR opendesigner_scaled_count "${opendesigner_scaled_count} + 1")
            endif()
        endforeach()
        message(STATUS
            "Test timeout policy: ${opendesigner_scaled_count} registered TIMEOUT budgets "
            "multiplied by ${OPENDESIGNER_TEST_TIMEOUT_SCALE} (instrumented build)")
    endif()
endif()

option(OPENDESIGNER_REQUIRE_QUALITY_CONTEXTS "Require real contexts for quality analysis" OFF)
# Build-generated configuration scope; no baseline or corpus exclusions.
include(cmake/QualityCoverage.cmake)
opendesigner_quality_coverage()
