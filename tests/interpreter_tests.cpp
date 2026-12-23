#include "3dshit/interpreter.hpp"
#include "3dshit/file_watcher.hpp"
#include "3dshit/live_app.hpp"
#include "3dshit/viewport_camera.hpp"

#include <cassert>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <set>
#include <string>
#include <utility>

using namespace threedshit;

namespace {

bool close(float left, float right) { return std::fabs(left - right) < 0.0001F; }

void catalog_exposes_each_builtin_once() {
    PartCatalog catalog;
    assert(catalog.definitions().size() == 11);
    std::set<std::string_view> words;
    for (const PartDefinition& definition : catalog.definitions()) {
        assert(!definition.word.empty());
        assert(definition.word == primitive_name(definition.primitive));
        assert(words.insert(definition.word).second);
        assert(catalog.find(definition.word) == &definition);
    }
    assert(catalog.find("unknown") == nullptr);
}

void evaluates_every_primitive_and_properties() {
    const std::string source = R"(\ a Forth comment
cube "body" name 0 0.5 0 position 0 45 0 rotation 2 1 3 scale 0 -0.5 0 pivot "#d97706" color add
wedge add
cylinder 1 0 0 color add // numeric RGB
cone add
sphere add
plane add # shell-style comment
)";
    ModelDocument model;
    EvaluationResult result = evaluate(source, model);
    assert(result.ok());
    assert(model.size() == 6);
    for (std::size_t i = 0; i < model.size(); ++i) {
        assert(model.parts()[i].id == i + 1);
    }
    const Part& cube = model.parts()[0];
    assert(cube.primitive == Primitive::Cube);
    assert(cube.name == "body");
    assert(close(cube.transform.position.y, 0.5F));
    assert(close(cube.transform.rotation.y, 45.0F));
    assert(cube.transform.scale == (Vec3{2.0F, 1.0F, 3.0F}));
    assert(cube.transform.pivot == (Vec3{0.0F, -0.5F, 0.0F}));
    assert(close(cube.color.r, 217.0F / 255.0F));
    assert(model.parts()[1].primitive == Primitive::Wedge);
    assert(model.parts()[2].primitive == Primitive::Cylinder);
    assert(model.parts()[3].primitive == Primitive::Cone);
    assert(model.parts()[4].primitive == Primitive::Sphere);
    assert(model.parts()[5].primitive == Primitive::Plane);
    assert(model.find(4) == &model.parts()[3]);
}

void evaluation_is_fresh_and_atomic() {
    ModelDocument model;
    assert(evaluate("cube add", model));
    assert(model.size() == 1);
    assert(model.parts()[0].primitive == Primitive::Cube);

    EvaluationResult bad = evaluate("sphere add\nwat", model);
    assert(!bad.ok());
    assert(bad.diagnostics.size() == 1);
    assert(bad.diagnostics[0].line == 2);
    assert(bad.diagnostics[0].column == 1);
    assert(model.size() == 1);
    assert(model.parts()[0].primitive == Primitive::Cube);

    assert(evaluate("plane add", model));
    assert(model.size() == 1);
    assert(model.parts()[0].id == 1);
    assert(model.parts()[0].primitive == Primitive::Plane);
}

void selects_viewport_camera_modes_atomically() {
    struct Accepted {
        const char* source;
        ViewportCameraMode expected;
    };
    const Accepted accepted[] = {
        {"cube add", ViewportCameraMode::OrbitPerspective},
        {"camera-perspective cube add", ViewportCameraMode::OrbitPerspective},
        {"camera-orthographic cube add", ViewportCameraMode::OrbitOrthographic},
        {"camera-fixed-perspective cube add", ViewportCameraMode::FixedPerspective},
        {"camera-fixed-orthographic cube add", ViewportCameraMode::FixedOrthographic},
        {"camera-orthographic camera-perspective cube add",
         ViewportCameraMode::OrbitPerspective},
        {"0 if camera-fixed-perspective else camera-orthographic then cube add",
         ViewportCameraMode::OrbitOrthographic},
        {": fixed camera-fixed-orthographic ; 0 if fixed then cube add",
         ViewportCameraMode::OrbitPerspective},
        {": fixed camera-fixed-orthographic ; 2 times fixed end cube add",
         ViewportCameraMode::FixedOrthographic},
    };
    ModelDocument model;
    for (const Accepted& test : accepted) {
        const EvaluationResult result = evaluate(test.source, model);
        assert(result.ok());
        assert(result.camera_mode == test.expected);
    }

    const EvaluationResult failed =
        evaluate("camera-fixed-orthographic sphere add unknown", model);
    assert(!failed.ok());
    assert(!failed.camera_mode.has_value());
    assert(model.size() == 1);
    assert(model.parts().front().primitive == Primitive::Cube);
}

void classifies_and_bounds_viewport_camera_state() {
    assert(!viewport_camera_is_orthographic(ViewportCameraMode::OrbitPerspective));
    assert(viewport_camera_is_orthographic(ViewportCameraMode::OrbitOrthographic));
    assert(!viewport_camera_is_orthographic(ViewportCameraMode::FixedPerspective));
    assert(viewport_camera_is_orthographic(ViewportCameraMode::FixedOrthographic));
    assert(viewport_camera_is_orbiting(ViewportCameraMode::OrbitPerspective));
    assert(viewport_camera_is_orbiting(ViewportCameraMode::OrbitOrthographic));
    assert(!viewport_camera_is_orbiting(ViewportCameraMode::FixedPerspective));
    assert(!viewport_camera_is_orbiting(ViewportCameraMode::FixedOrthographic));
    assert(close(viewport_camera_default_fovy(ViewportCameraMode::OrbitPerspective), 45.0F));
    assert(close(viewport_camera_default_fovy(ViewportCameraMode::FixedOrthographic), 10.0F));
    assert(close(viewport_camera_orthographic_zoom(10.0F, 1.0F), 9.0F));
    assert(close(viewport_camera_orthographic_zoom(1.0F, 100.0F), 1.0F));
    assert(close(viewport_camera_orthographic_zoom(250.0F, -100.0F), 250.0F));

    const LiveAppOptions defaults;
    assert(defaults.width == 1280 && defaults.height == 720);
    assert(close(viewport_aspect_ratio(defaults.width, defaults.height), 16.0F / 9.0F));
    assert(close(viewport_aspect_ratio(1440, 1000), 1.44F));
    assert(close(viewport_aspect_ratio(0, 720), 0.0F));
}

void selects_viewport_lighting_atomically() {
    ModelDocument model;
    const EvaluationResult result = evaluate(
        "1 2 2 light-direction 0.75 light-intensity cube add", model);
    assert(result.ok());
    assert(result.lighting.has_value());
    assert(close(result.lighting->direction.x, 1.0F / 3.0F));
    assert(close(result.lighting->direction.y, 2.0F / 3.0F));
    assert(close(result.lighting->direction.z, 2.0F / 3.0F));
    const Vec3& authored_direction = result.lighting->direction;
    assert(close(authored_direction.x * authored_direction.x +
                     authored_direction.y * authored_direction.y +
                     authored_direction.z * authored_direction.z,
                 1.0F));
    assert(close(result.lighting->intensity, 0.75F));

    const EvaluationResult fill = evaluate(
        "\"#80c0ff\" sky-color \"#402010ff\" ground-color 0.35 fill-intensity "
        "\"#ffc080\" rim-color 0.4 rim-intensity 5 rim-power cube add",
        model);
    assert(fill.ok());
    assert(fill.lighting.has_value());
    assert(close(fill.lighting->sky_color.r, 128.0F / 255.0F));
    assert(close(fill.lighting->sky_color.g, 192.0F / 255.0F));
    assert(close(fill.lighting->sky_color.b, 1.0F));
    assert(close(fill.lighting->ground_color.r, 64.0F / 255.0F));
    assert(close(fill.lighting->ground_color.g, 32.0F / 255.0F));
    assert(close(fill.lighting->ground_color.b, 16.0F / 255.0F));
    assert(close(fill.lighting->fill_intensity, 0.35F));
    assert(close(fill.lighting->rim_color.r, 1.0F));
    assert(close(fill.lighting->rim_color.g, 192.0F / 255.0F));
    assert(close(fill.lighting->rim_color.b, 128.0F / 255.0F));
    assert(close(fill.lighting->rim_intensity, 0.4F));
    assert(close(fill.lighting->rim_power, 5.0F));

    const EvaluationResult defaults = evaluate("cube add", model);
    assert(defaults.ok());
    assert(defaults.lighting == ViewportLighting{});
    assert(defaults.lighting->direction == (Vec3{0.0F, 1.0F, 0.0F}));
    const Vec3& default_direction = defaults.lighting->direction;
    assert(close(default_direction.x * default_direction.x +
                     default_direction.y * default_direction.y +
                     default_direction.z * default_direction.z,
                 1.0F));

    const EvaluationResult failed = evaluate(
        "0 0 0 light-direction 0.5 light-intensity sphere add", model);
    assert(!failed.ok());
    assert(!failed.lighting.has_value());
    assert(model.size() == 1);
    assert(model.parts().front().primitive == Primitive::Cube);

    const EvaluationResult bad_intensity = evaluate("1.1 light-intensity cube add", model);
    assert(!bad_intensity.ok());
    assert(bad_intensity.diagnostics.size() == 1);
    assert(bad_intensity.diagnostics.front().message ==
           "'light-intensity' expects a number in [0,1]");
    const EvaluationResult bad_direction = evaluate("1 2 light-direction cube add", model);
    assert(!bad_direction.ok());
    assert(bad_direction.diagnostics.size() == 1);
    assert(bad_direction.diagnostics.front().message ==
           "'light-direction' expects: x y z");
    const EvaluationResult bad_fill = evaluate("1.1 fill-intensity cube add", model);
    assert(!bad_fill.ok());
    assert(!bad_fill.lighting.has_value());
    assert(bad_fill.diagnostics.front().message ==
           "'fill-intensity' expects a number in [0,1]");
    const EvaluationResult bad_sky = evaluate("\"blue\" sky-color cube add", model);
    assert(!bad_sky.ok());
    assert(!bad_sky.lighting.has_value());
    assert(bad_sky.diagnostics.front().message ==
           "'sky-color' expects #RRGGBB or #RRGGBBAA");
    const EvaluationResult bad_rim = evaluate("17 rim-power cube add", model);
    assert(!bad_rim.ok());
    assert(!bad_rim.lighting.has_value());
    assert(bad_rim.diagnostics.front().message ==
           "'rim-power' expects a number in [1,16]");

    const EvaluationResult effects = evaluate(
        "\"#102030ff\" outline-color 0.08 outline-width "
        "\"#40302080\" shadow-color 0.65 shadow-opacity 0.75 shadow-softness cube add",
        model);
    assert(effects.ok());
    assert(effects.effects.has_value());
    assert(close(effects.effects->outline_color.r, 16.0F / 255.0F));
    assert(close(effects.effects->outline_color.g, 32.0F / 255.0F));
    assert(close(effects.effects->outline_width, 0.08F));
    assert(close(effects.effects->shadow_color.r, 64.0F / 255.0F));
    assert(close(effects.effects->shadow_color.a, 128.0F / 255.0F));
    assert(close(effects.effects->shadow_opacity, 0.65F));
    assert(close(effects.effects->shadow_softness, 0.75F));

    const auto lit = evaluate("0.7 cast-shadow 0.5 occlusion rounded-box 0.12 corner-radius "
                              "3 bevel-segments 0.8 emission add capture", model);
    assert(lit.ok() && close(lit.effects->cast_shadow, 0.7F));
    assert(close(lit.captures.front().effects.occlusion, 0.5F));
    assert(close(lit.captures.front().effects.cast_shadow, 0.7F));
    assert(close(model.parts()[0].parameters.corner_radius, 0.12F));
    assert(model.parts()[0].parameters.bevel_segments == 3);
    assert(close(model.parts()[0].material_override->emission, 0.8F));

    const EvaluationResult default_effects = evaluate("cube add", model);
    assert(default_effects.ok());
    assert(default_effects.effects == ViewportEffects{});
    const EvaluationResult bad_width = evaluate("0.3 outline-width cube add", model);
    assert(!bad_width.ok());
    assert(!bad_width.effects.has_value());
    assert(bad_width.diagnostics.front().message ==
           "'outline-width' expects a number in [0,0.25]");
}

void stores_renderer_independent_material_metadata() {
    ModelDocument model;
    const EvaluationResult result = evaluate("3dshit 1\ncube add", model);
    assert(result.ok());
    assert(model.material_default() == MaterialStyle{});
    assert(!model.parts().front().material_override.has_value());

    Part reserved{0, Primitive::Sphere};
    reserved.material_override = MaterialStyle{1.0F, 0.75F, 0.1F};
    ModelDocument with_override;
    with_override.add(reserved);
    assert(with_override.validate().empty());
    assert((with_override.parts().front().material_override ==
            std::optional<MaterialStyle>{MaterialStyle{1.0F, 0.75F, 0.1F}}));

    Part invalid{0, Primitive::Cube};
    invalid.material_override = MaterialStyle{0.0F, 2.0F, 0.25F};
    ModelDocument invalid_model;
    invalid_model.add(std::move(invalid));
    const auto diagnostics = invalid_model.validate();
    assert(diagnostics.size() == 1);
    assert(diagnostics.front().message ==
           "material components must be finite and in [0, 1]");

    ModelDocument invalid_default;
    invalid_default.set_material_default(MaterialStyle{0.0F, 0.5F, 1.5F});
    const auto default_diagnostics = invalid_default.validate();
    assert(default_diagnostics.size() == 1);
    assert(default_diagnostics.front().global);
    assert(default_diagnostics.front().message ==
           "material defaults must be finite and in [0, 1]");
}

void versions_the_language_explicitly_and_compatibly() {
    ModelDocument model;
    struct Accepted { const char* source; Primitive primitive; };
    const Accepted accepted[] = {
        {"\\ leading comment\n# another comment\n// and another\n3dshit 1\ncube add",
         Primitive::Cube},
        {"3dshit 1.0\nwedge add", Primitive::Wedge},
        {"3dshit +1\ncone add", Primitive::Cone},
        {"3dshit 01\nplane add", Primitive::Plane},
        // Legacy files intentionally run as version 1 while declarations remain optional.
        {"sphere add", Primitive::Sphere},
    };
    for (const Accepted& test : accepted) {
        const auto result = evaluate(test.source, model);
        assert(result.ok());
        assert(result.language_version == 1);
        assert(model.size() == 1);
        assert(model.parts()[0].primitive == test.primitive);
    }

    struct Rejected {
        const char* source;
        std::size_t line;
        std::size_t column;
        const char* message;
        bool version_selected;
    };
    const Rejected rejected[] = {
        {"3dshit", 1, 1,
         "'3dshit' expects a non-negative integer language version", false},
        {"3dshit -1", 1, 8,
         "'3dshit' expects a non-negative integer language version", false},
        {"3dshit 1.5", 1, 8,
         "'3dshit' expects a non-negative integer language version", false},
        {"3dshit 0", 1, 8,
         "unsupported 3dshit language version 0; supported version is 1", false},
        {"3dshit 2", 1, 8,
         "unsupported 3dshit language version 2; supported version is 1", false},
        {"3dshit latest", 1, 8,
         "'3dshit' expects a non-negative integer language version", false},
        {"3dshit 1foo", 1, 8,
         "'3dshit' expects a non-negative integer language version", false},
        {"3dshit 1e999", 1, 8, "number is out of range", false},
        {"cube add\n3dshit 1", 2, 1,
         "language version declaration must be first", false},
        {": hidden 3dshit 1 ;\nsphere add", 1, 10,
         "language version declaration must be first", false},
        {": 3dshit cube ;", 1, 3,
         "'3dshit' is reserved for the language version directive", false},
        {"1 constant 3dshit\ncube add", 1, 12,
         "'3dshit' is reserved for the language version directive", false},
        {"0 times\n 3dshit 1\nend\ncube add", 2, 2,
         "language version declaration must be first", false},
        {"3dshit 1\n0 times 3dshit 1 end", 2, 9,
         "language version declaration must be first", true},
    };
    for (const Rejected& test : rejected) {
        assert(evaluate("sphere add", model));
        const auto result = evaluate(test.source, model);
        assert(!result);
        assert(result.diagnostics.size() == 1);
        assert(result.diagnostics[0].line == test.line);
        assert(result.diagnostics[0].column == test.column);
        assert(result.diagnostics[0].message == test.message);
        assert(result.language_version.has_value() == test.version_selected);
        if (test.version_selected) assert(result.language_version == 1);
        assert(model.size() == 1);
        assert(model.parts()[0].primitive == Primitive::Sphere);
    }

    const auto later_error = evaluate("3dshit 1\nunknown", model);
    assert(!later_error);
    assert(later_error.language_version == 1);
}

void accepts_explicit_transaction_markers() {
    ModelDocument model;
    assert(evaluate("begin cube add commit", model));
    assert(model.size() == 1);
    assert(!evaluate("cube begin add", model));
    assert(model.size() == 1);
}

void duplicates_unfinished_parts_independently() {
    ModelDocument model;
    const auto result = evaluate(
        "cube \"source\" name 1 2 3 position dup \"copy\" name 1 0 0 color add add",
        model);
    assert(result.ok());
    assert(model.size() == 2);
    assert(model.parts()[0].id == 1);
    assert(model.parts()[0].name == "copy");
    assert(close(model.parts()[0].color.r, 1.0F));
    assert(close(model.parts()[0].color.g, 0.0F));
    assert(model.parts()[1].id == 2);
    assert(model.parts()[1].name == "source");
    assert(model.parts()[1].transform.position == (Vec3{1.0F, 2.0F, 3.0F}));
    assert(model.parts()[1].color == Color{});
}

void evaluates_reusable_definitions() {
    ModelDocument model;
    const auto result = evaluate(R"(
: make-red "#ef4444" color ;
: make-block cube make-red ;
: place position add ;
make-block "first" name 1 2 3 place
)", model);
    assert(result.ok());
    assert(model.size() == 1);
    assert(model.parts()[0].name == "first");
    assert(model.parts()[0].transform.position == (Vec3{1.0F, 2.0F, 3.0F}));
    assert(close(model.parts()[0].color.r, 239.0F / 255.0F));

    // Definitions are collected before execution, so forward references work.
    assert(evaluate(": first second ; : second sphere ; first add", model));
    assert(model.parts()[0].primitive == Primitive::Sphere);
}

void evaluates_numeric_arithmetic() {
    ModelDocument model;
    const auto result = evaluate(
        "cube 2 3 + 9 4 - 2 3 * position 8 2 / 3 2 - 5 2 + scale add",
        model);
    assert(result.ok());
    assert(model.size() == 1);
    assert(model.parts()[0].transform.position == (Vec3{5.0F, 5.0F, 6.0F}));
    assert(model.parts()[0].transform.scale == (Vec3{4.0F, 1.0F, 7.0F}));
}

void evaluates_stack_words_and_logic() {
    ModelDocument model;
    const auto result = evaluate(R"(
1 2 swap drop 2 = if cube add else sphere add then
1 2 over + + 4 = if
  1 2 3 rot drop swap > if cone add then
else
  wedge add
then
)", model);
    assert(result.ok());
    assert(model.size() == 2);
    assert(model.parts().front().primitive == Primitive::Cube);
    assert(model.parts().back().primitive == Primitive::Cone);

    const auto boolean_result = evaluate(
        "0 not 2 3 < and 4 3 > or if cube add then", model);
    assert(boolean_result.ok());
    assert(model.size() == 1);
    assert(model.parts().front().primitive == Primitive::Cube);
}

void rejects_invalid_stack_words_and_logic_atomically() {
    ModelDocument model;
    assert(evaluate("cube add", model));
    const auto check = [&](std::string_view source, std::string_view message) {
        const auto result = evaluate(source, model);
        assert(!result);
        assert(result.diagnostics.size() == 1);
        assert(result.diagnostics.front().message == message);
        assert(model.size() == 1);
        assert(model.parts().front().primitive == Primitive::Cube);
    };
    check("drop", "'drop' requires a value");
    check("swap", "'swap' expects two values");
    check("1 over", "'over' expects two values");
    check("1 2 rot", "'rot' expects three values");
    check("1 =", "'=' expects: number number");
    check("\"not-a-number\" not", "'not' expects: number");
    check("1 and", "'and' expects: number number");
}

void rejects_invalid_arithmetic_atomically() {
    ModelDocument model;
    assert(evaluate("cube add", model));

    const auto check = [&](std::string_view source, std::string_view message) {
        const auto result = evaluate(source, model);
        assert(!result);
        assert(result.diagnostics.size() == 1);
        assert(result.diagnostics[0].message == message);
        assert(model.size() == 1);
        assert(model.parts()[0].primitive == Primitive::Cube);
    };
    check("1 +", "'+' expects: number number");
    check("cube 1 +", "'+' expects: number number");
    check("1 0 /", "'/' division by zero");
    check("1e308 1e308 *", "'*' produced a non-finite result");
}

void evaluates_bounded_repetition() {
    ModelDocument model;
    const auto result = evaluate(
        "4 times cube i 2 * 0 0 position add end",
        model);
    assert(result.ok());
    assert(model.size() == 4);
    for (std::size_t index = 0; index < model.size(); ++index) {
        assert(close(model.parts()[index].transform.position.x,
                     static_cast<float>(index * 2)));
    }

    assert(evaluate("2 times 3 times cube add end end", model));
    assert(model.size() == 6);
    assert(evaluate("0 times cube add end", model));
    assert(model.empty());
    assert(evaluate(": pair 2 times sphere add end ; pair", model));
    assert(model.size() == 2);
}

void rejects_invalid_or_unbounded_repetition_atomically() {
    ModelDocument model;
    assert(evaluate("cube add", model));

    const auto check = [&](std::string_view source, std::string_view message) {
        const auto result = evaluate(source, model);
        assert(!result);
        assert(result.diagnostics.size() == 1);
        assert(result.diagnostics[0].message == message);
        assert(model.size() == 1);
        assert(model.parts()[0].primitive == Primitive::Cube);
    };
    check("times end", "'times' expects a non-negative integer");
    check("-1 times end", "'times' expects a non-negative integer");
    check("1.5 times end", "'times' expects a non-negative integer");
    check("i", "'i' requires an active loop");
    check("1 times cube add", "'times' is missing 'end'");
    check("end", "unexpected 'end'");

    Interpreter few_repetitions({100, 32, 8, 128, 100, 8, 2, 8});
    const auto excessive = few_repetitions.evaluate("3 times cube add end", model);
    assert(!excessive);
    assert(excessive.diagnostics[0].message == "repetition limit exceeded");
    assert(model.size() == 1);

    Interpreter shallow_loops({100, 32, 8, 128, 100, 8, 8, 1});
    const auto nested = shallow_loops.evaluate(
        "1 times 1 times cube add end end", model);
    assert(!nested);
    assert(nested.diagnostics[0].message == "loop depth limit exceeded");
    assert(model.size() == 1);

    Interpreter few_instructions({100, 32, 8, 128, 4, 8, 8, 8});
    const auto expensive = few_instructions.evaluate("3 times cube add end", model);
    assert(!expensive);
    assert(expensive.diagnostics[0].message == "instruction limit exceeded");
    assert(model.size() == 1);
}

void evaluates_nested_conditionals() {
    ModelDocument model;
    const auto result = evaluate(R"(
: choose-shape
  i if
    i 1 - if cube else cone then
  else
    sphere
  then
;
3 times choose-shape i 2 * 0 0 position add end
)", model);
    assert(result.ok());
    assert(model.size() == 3);
    assert(model.parts()[0].primitive == Primitive::Sphere);
    assert(model.parts()[1].primitive == Primitive::Cone);
    assert(model.parts()[2].primitive == Primitive::Cube);
    assert(model.parts()[2].transform.position.x == 4.0F);

    // A skipped branch has no runtime effects, including unknown words and
    // stack errors, while either non-zero sign selects the true branch.
    assert(evaluate("0 if unknown-word else cube add then", model));
    assert(model.size() == 1);
    assert(model.parts()[0].primitive == Primitive::Cube);
    assert(evaluate("-2 if sphere add else unknown-word then", model));
    assert(model.size() == 1);
    assert(model.parts()[0].primitive == Primitive::Sphere);

    // Conditions compose with immutable constants and arithmetic, and a false
    // conditional without an else branch has no effect.
    assert(evaluate("2 constant n n 1 - if cone add then", model));
    assert(model.size() == 1 && model.parts()[0].primitive == Primitive::Cone);
    assert(evaluate("0 if sphere add then cube add", model));
    assert(model.size() == 1 && model.parts()[0].primitive == Primitive::Cube);

    // Control-looking constant names are syntactic data. They must neither
    // participate in matching nor execute when their branch is skipped.
    assert(evaluate("0 if 1 constant if else cube add then", model));
    assert(model.size() == 1 && model.parts()[0].primitive == Primitive::Cube);
    assert(evaluate("1 if cube add else 1 constant then then", model));
    assert(model.size() == 1 && model.parts()[0].primitive == Primitive::Cube);
    assert(evaluate("0 if 1 constant times else sphere add then", model));
    assert(model.size() == 1 && model.parts()[0].primitive == Primitive::Sphere);
    assert(evaluate("1 times 0 if 1 constant end else cone add then end", model));
    assert(model.size() == 1 && model.parts()[0].primitive == Primitive::Cone);

    // A constant named `constant` is still only one declaration. In a skipped
    // branch the following control marker must retain its executable role.
    assert(evaluate("0 if 1 constant constant if then else sphere add then", model));
    assert(model.size() == 1 && model.parts()[0].primitive == Primitive::Sphere);
    assert(evaluate("0 times 1 constant constant times end end cube add", model));
    assert(model.size() == 1 && model.parts()[0].primitive == Primitive::Cube);
}

void rejects_malformed_conditionals_atomically() {
    ModelDocument model;
    assert(evaluate("cube add", model));

    const auto check = [&](std::string_view source, std::string_view message,
                           std::size_t line, std::size_t column) {
        const auto result = evaluate(source, model);
        assert(!result);
        assert(result.diagnostics.size() == 1);
        assert(result.diagnostics[0].message == message);
        assert(result.diagnostics[0].line == line);
        if (result.diagnostics[0].column != column) {
            std::cerr << "unexpected diagnostic column for '" << source << "': got "
                      << result.diagnostics[0].column << ", expected " << column << '\n';
        }
        assert(result.diagnostics[0].column == column);
        assert(model.size() == 1);
        assert(model.parts()[0].primitive == Primitive::Cube);
    };
    check("if then", "'if' expects a numeric condition", 1, 1);
    check("0 if\n cube add", "'if' is missing 'then'", 1, 3);
    check("0 if cube add else sphere add else cone add then",
          "conditional has multiple 'else' markers", 1, 31);
    check("0 if cube add then\nelse", "unexpected 'else'", 2, 1);
    check("0 if cube add then\nthen", "unexpected 'then'", 2, 1);

    // Structural validation happens before execution, including definitions
    // that are never called and branches that are never selected.
    check("0 if cube add else 1 if sphere add then",
          "'if' is missing 'then'", 1, 3);
    check(": unused 0 if cube add ; cube add",
          "'if' is missing 'then'", 1, 12);
    check("0 times 1 if cube add end",
          "unexpected 'end'", 1, 23);

    // A selected control-word constant name reaches normal constant collision
    // validation without confusing structural preflight.
    check("1 if 1 constant if then", "cannot define constant 'if'", 1, 17);
    check("1 times 1 constant end end", "cannot define constant 'end'", 1, 20);

    Interpreter few_instructions({100, 32, 8, 128, 2, 8});
    const auto expensive = few_instructions.evaluate(
        "1 if sphere add else cube add then", model);
    assert(!expensive);
    assert(expensive.diagnostics[0].message == "instruction limit exceeded");
    assert(model.size() == 1);

    InterpreterLimits shallow_limits;
    shallow_limits.max_control_depth = 2;
    Interpreter shallow_control(shallow_limits);
    const auto just_over = shallow_control.evaluate(
        "1 if 1 times 1 if sphere add then end then", model);
    assert(!just_over);
    assert(just_over.diagnostics.size() == 1);
    assert(just_over.diagnostics[0].message == "control depth limit exceeded");
    assert(model.size() == 1 && model.parts()[0].primitive == Primitive::Cube);

    // The same mixed nesting exactly at the configured bound is accepted.
    shallow_limits.max_control_depth = 3;
    Interpreter exact_control(shallow_limits);
    const auto exact = exact_control.evaluate(
        "1 if 1 times 1 if sphere add then end then", model);
    assert(exact.ok());
    assert(model.size() == 1 && model.parts()[0].primitive == Primitive::Sphere);
}

void rejects_invalid_or_unbounded_definitions() {
    ModelDocument model;
    assert(evaluate("cube add", model));

    const auto check = [&](std::string_view source, std::string_view message) {
        const auto result = evaluate(source, model);
        assert(!result);
        assert(result.diagnostics.size() == 1);
        assert(result.diagnostics[0].message == message);
        assert(model.size() == 1);
        assert(model.parts()[0].primitive == Primitive::Cube);
    };
    check(":", "':' expects a word name");
    check(": 12 cube ;", "':' expects a word name");
    check(": cube sphere ;", "cannot redefine built-in word 'cube'");
    check(": shape cube ; : shape sphere ;", "duplicate definition 'shape'");
    check(": outer : inner ; ;", "nested definitions are not allowed");
    check(": shape cube", "definition 'shape' is missing ';'");
    check(";", "unexpected ';'");

    Interpreter shallow_calls({100, 32, 8, 128, 100, 4});
    auto recursive = shallow_calls.evaluate(": forever forever ; forever", model);
    assert(!recursive);
    assert(recursive.diagnostics[0].message == "call depth limit exceeded");
    assert(model.size() == 1);

    Interpreter few_instructions({100, 32, 8, 128, 2, 8});
    auto expensive = few_instructions.evaluate(": shape cube ; shape add", model);
    assert(!expensive);
    assert(expensive.diagnostics[0].message == "instruction limit exceeded");
    assert(model.size() == 1);
}

void evaluates_parameterized_components_and_rotated_children() {
    ModelDocument model;
    const auto result = evaluate(R"(
: jewel { size tint }
  cube size 1 size scale tint color 1 0 0 position add
;
component jewel
"jewel" describe
2 "#ff0000" jewel 0 0 90 rotation add
3 "#00ff00" jewel 0 0 180 rotation add
)", model);
    assert(result.ok());
    assert(model.size() == 2);
    assert(close(model.parts()[0].transform.position.x, 0.0F));
    assert(close(model.parts()[0].transform.position.y, 1.0F));
    assert(close(model.parts()[1].transform.position.x, -1.0F));
    assert(close(model.parts()[0].transform.scale.x, 2.0F));
    assert(close(model.parts()[1].transform.scale.x, 3.0F));
    assert(close(model.parts()[0].color.r, 1.0F));
    assert(close(model.parts()[1].color.g, 1.0F));
    assert(result.output[0].find("component size tint") != std::string::npos);
    const auto invalid = evaluate(": item { x x } cube add ; component item", model);
    assert(!invalid);
    assert(model.size() == 2);
    assert(invalid.diagnostics[0].message ==
           "invalid or duplicate component parameter 'x'");
    const auto reserved = evaluate(": item { cube } cube add ; component item", model);
    assert(!reserved);
    assert(reserved.diagnostics[0].message ==
           "invalid or duplicate component parameter 'cube'");
    const auto collision = evaluate(
        ": other cube add ; : item { other } cube add ; component item", model);
    assert(!collision);
    assert(collision.diagnostics[0].message ==
           "component parameter 'other' conflicts with a definition");
    const auto missing = evaluate(": item { x } cube add ; component item item add", model);
    assert(!missing);
    assert(missing.diagnostics[0].message == "component 'item' expects 1 arguments");
    assert(model.size() == 2);

    const auto nested = evaluate(R"(
7 constant size
: inner { size } cube size 1 1 scale add ; component inner
: outer { size } size 2 * inner add cube size 1 1 scale add ; component outer
2 outer add
)", model);
    assert(nested.ok());
    assert(model.size() == 2);
    assert(close(model.parts()[0].transform.scale.x, 4.0F));
    assert(close(model.parts()[1].transform.scale.x, 2.0F));

    const auto captured = evaluate(R"(
"#ff0000" constant tint
: item { tint } cube tint color add ; component item
tint item
"#0000ff" constant tint
add
)", model);
    assert(captured.ok());
    assert(model.size() == 1);
    assert(close(model.parts()[0].color.r, 1.0F));
    assert(close(model.parts()[0].color.b, 0.0F));

    const auto wrong_type = evaluate(R"(
: item { x } cube x 1 1 scale add ; component item
cube item add
)", model);
    assert(!wrong_type);
    assert(wrong_type.diagnostics[0].message ==
           "component 'item' expects numeric or string arguments");
    assert(model.size() == 1);

    const auto mirrored = evaluate(R"(
: item wedge 1 0 0 position 0 0 90 rotation add ; component item
item -1 1 1 scale add
)", model);
    assert(mirrored.ok());
    assert(model.size() == 1);
    assert(close(model.parts()[0].transform.position.x, -1.0F));
    assert(close(model.parts()[0].transform.rotation.z, -90.0F));
    assert(close(model.parts()[0].transform.scale.x, -1.0F));

    const auto nested_rotation = evaluate(R"(
: inner cube 1 0 0 position add ; component inner
: outer inner 1 0 0 position add ; component outer
outer 0 0 90 rotation add
)", model);
    assert(nested_rotation.ok());
    assert(model.size() == 1);
    assert(close(model.parts()[0].transform.position.x, 0.0F));
    assert(close(model.parts()[0].transform.position.y, 2.0F));

    const auto pivoted = evaluate(R"(
: item cube 1 0 0 position add ; component item
item 1 0 0 pivot 0 0 180 rotation add
)", model);
    assert(pivoted.ok());
    assert(model.size() == 1);
    assert(close(model.parts()[0].transform.position.x, 1.0F));
    assert(close(model.parts()[0].transform.position.y, 0.0F));

    const auto shear = evaluate(R"(
: item cube 0 0 90 rotation add ; component item
item 2 1 1 scale add
)", model);
    assert(!shear);
    assert(shear.diagnostics[0].message ==
           "component transforms require a representable rotation and scale");
    assert(model.size() == 1);
}

void preserves_cone_top_radius_in_model() {
    ModelDocument model;
    const auto result = evaluate("cone 0.35 top-radius add", model);
    assert(result.ok());
    assert(model.size() == 1);
    assert(model.parts()[0].primitive == Primitive::Cone);
    assert(close(model.parts()[0].parameters.top_radius, 0.35F));
    const auto invalid = evaluate("cone 4.1 top-radius add", model);
    assert(!invalid);
    assert(model.size() == 1);
}

void supports_deterministic_introspection() {
    ModelDocument model;
    const auto result = evaluate(R"(
: z-shape cube ;
: a-shape sphere ;
words
"cube" describe
"a-shape" describe
cube add
validate
)", model);
    assert(result.ok());
    assert(model.size() == 1);
    assert(result.output.size() == 4);
    assert(result.output[0].starts_with(
        "cube wedge cylinder cone sphere plane torus capsule pipe rounded-box "));
    assert(result.output[0].ends_with(
        "validate constant group end-group if else then camera-perspective "
        "camera-orthographic camera-fixed-perspective camera-fixed-orthographic "
        "light-direction light-intensity sky-color ground-color fill-intensity "
        "rim-color rim-intensity rim-power "
        "outline-color outline-width shadow-color shadow-opacity shadow-softness cast-shadow occlusion "
        "sides rings segments top-radius "
        "major-radius tube-radius corner-radius bevel-segments mirror-x mirror-y "
        "mirror-z radial-add planar-add opacity metallic roughness specular emission "
        "opaque cutout alpha-blend "
        "camera-position camera-target camera-up camera-fov camera-zoom camera-orbit capture "
        "frame-fit anchor-center anchor-bottom anchor-custom frame-padding mix lighten darken "
        "a-shape z-shape"));
    assert(result.output[0].find("constant group") != std::string::npos);
    assert(result.output[1] == "cube ( -- part ) Create a cube.");
    assert(result.output[2] == "a-shape ( user-defined )");
    assert(result.output[3] == "valid model: 1 part");

    const auto unknown = evaluate("\"missing\" describe", model);
    assert(!unknown);
    assert(unknown.diagnostics[0].message == "unknown word 'missing'");
    assert(model.size() == 1);

    const auto wrong_type = evaluate("1 describe", model);
    assert(!wrong_type);
    assert(wrong_type.diagnostics[0].message ==
           "'describe' expects a word name string");
    assert(model.size() == 1);

    const auto invalid = evaluate("cube 2 0 0 color add validate", model);
    assert(!invalid);
    assert(invalid.diagnostics[0].message ==
           "invalid part 1: color components must be finite and in [0, 1]");
    assert(model.size() == 1);
}

void evaluates_scoped_constants() {
    ModelDocument model;
    const auto result = evaluate(R"(
2 constant spacing
"#22c55e" constant paint
3 times
  cube i spacing * 0 0 position paint color add
end
"spacing" describe
words
)", model);
    assert(result.ok());
    assert(model.size() == 3);
    assert(model.parts()[2].transform.position.x == 4.0F);
    assert(close(model.parts()[0].color.g, 197.0F / 255.0F));
    assert(result.output.size() == 2);
    assert(result.output[0] == "spacing ( -- number ) Numeric constant.");
    assert(result.output[1].ends_with("paint spacing"));

    // Constants do not leak into later complete-file evaluations.
    const auto scoped = evaluate("spacing", model);
    assert(!scoped);
    assert(scoped.diagnostics[0].message == "unknown word 'spacing'");
    assert(model.size() == 3);
}

void rejects_invalid_constants_atomically() {
    ModelDocument model;
    assert(evaluate("cube add", model));

    const auto check = [&](std::string_view source, std::string_view message) {
        const auto result = evaluate(source, model);
        assert(!result);
        assert(result.diagnostics.size() == 1);
        assert(result.diagnostics[0].message == message);
        assert(model.size() == 1);
    };
    check("constant value", "'constant' expects a number or string value");
    check("cube constant shape", "'constant' expects a number or string value");
    check("1 constant", "'constant' expects a following word name");
    check("1 constant cube", "cannot define constant 'cube'");
    check(": size 2 ; 1 constant size", "cannot define constant 'size'");
    ModelDocument rebound_model;
    const auto rebound = evaluate(
        "1 constant size 2 constant size cube size 0 0 position add", rebound_model);
    assert(rebound.ok());
    assert(rebound_model.size() == 1);
    assert(rebound_model.parts().front().transform.position.x == 2.0F);
}

void evaluates_reusable_component_with_redefined_palette() {
    ModelDocument model;
    const auto result = evaluate(R"(
: flag
  cube "top" name 0 0.44 0 position 0.95 0.22 0.12 scale "#f8fafc" color add
  cube "center" name 0 0 0 position 0.95 0.22 0.12 scale palette color add
  cube "bottom" name 0 -0.44 0 position 0.95 0.22 0.12 scale "#f8fafc" color add
;
component flag
"#ef4444" constant palette
flag 0 0 0 position add
"#3b82f6" constant palette
flag 3 0 0 position add
"#8b5cf6" constant palette
flag 6 0 0 position add
)", model);
    assert(result.ok());
    assert(model.size() == 9);
    const Color red{239.0F / 255.0F, 68.0F / 255.0F, 68.0F / 255.0F, 1.0F};
    const Color blue{59.0F / 255.0F, 130.0F / 255.0F, 246.0F / 255.0F, 1.0F};
    const Color violet{139.0F / 255.0F, 92.0F / 255.0F, 246.0F / 255.0F, 1.0F};
    assert(model.parts()[1].color == red);
    assert(model.parts()[4].color == blue);
    assert(model.parts()[7].color == violet);
}

void evaluates_nested_part_groups() {
    ModelDocument model;
    const auto result = evaluate(R"(
"robot" group
  cube "body" name add
  "arms" group
    cube "left" name add
    cube "right" name add
  end-group
end-group
sphere "ungrouped" name add
)", model);
    assert(result.ok());
    assert(model.size() == 4);
    assert(model.parts()[0].group_path == std::vector<std::string>{"robot"});
    assert(model.parts()[1].group_path ==
           (std::vector<std::string>{"robot", "arms"}));
    assert(model.parts()[2].group_path ==
           (std::vector<std::string>{"robot", "arms"}));
    assert(model.parts()[3].group_path.empty());

    Part invalid_group;
    invalid_group.group_path.emplace_back();
    ModelDocument invalid_model;
    invalid_model.add(std::move(invalid_group));
    const auto diagnostics = invalid_model.validate();
    assert(diagnostics.size() == 1);
    assert(diagnostics[0].message == "group names must not be empty");
}

void rejects_invalid_or_unbounded_groups_atomically() {
    ModelDocument model;
    assert(evaluate("cube add", model));

    const auto check = [&](std::string_view source, std::string_view message) {
        const auto result = evaluate(source, model);
        assert(!result);
        assert(result.diagnostics.size() == 1);
        assert(result.diagnostics[0].message == message);
        assert(model.size() == 1);
        assert(model.parts()[0].primitive == Primitive::Cube);
    };
    check("group", "'group' expects a name string");
    check("\"\" group", "group name must not be empty");
    check("end-group", "unexpected 'end-group'");
    check("\"outer\" group cube add", "'group' is missing 'end-group'");

    InterpreterLimits limits;
    limits.max_group_depth = 1;
    const auto too_deep = Interpreter(limits).evaluate(
        "\"outer\" group \"inner\" group end-group end-group", model);
    assert(!too_deep);
    assert(too_deep.diagnostics[0].message == "group depth limit exceeded");
    assert(model.size() == 1);
}

void evaluates_parameterized_primitives_and_symmetry() {
    ModelDocument model;
    const auto result = evaluate(R"(
torus 12 sides 8 rings 0.8 major-radius 0.2 tube-radius
  "ring" name
  mirror-x
  add
capsule 10 sides add
rounded-box add
cube "ray" name 4 45 radial-add
plane "grid" name 2 2 1.5 planar-add
)", model);
    assert(result.ok());
    assert(model.size() == 1 + 1 + 1 + 4 + 4);
    assert(model.parts()[0].primitive == Primitive::Torus);
    assert(model.parts()[0].parameters.sides == 12);
    assert(model.parts()[0].parameters.rings == 8);
    assert(close(model.parts()[0].parameters.major_radius, 0.8F));
    assert(close(model.parts()[0].parameters.tube_radius, 0.2F));
    assert(model.parts()[0].transform.scale.x == -1.0F);
    assert(model.parts()[3].name == "ray[radial-0]");
    assert(model.parts()[6].name == "ray[radial-3]");
    assert(model.parts()[7].name == "grid[grid-0-0]");
    assert(model.parts()[10].name == "grid[grid-1-1]");
    for (std::size_t index = 0; index < model.size(); ++index) {
        assert(model.parts()[index].id == index + 1);
    }
}

void cylinder_and_light_snapshots() {
    ModelDocument model;
    const auto result = evaluate(R"(
: lamp
  point-light 1 0 0 position "#ff8800" color 2.5 intensity 0.75 range add
;
component lamp
beveled-cylinder 32 sides 0.25 corner-radius 4 bevel-segments add
capture
lamp 2 3 4 position 0 0 90 rotation add
capture
point-light 0 0 1 color add
)", model);
    assert(result.ok() && model.size() == 1);
    const auto& wheel = model.parts().front();
    assert(wheel.primitive == Primitive::BeveledCylinder && wheel.id == 1);
    assert(wheel.parameters.sides == 32 && wheel.parameters.bevel_segments == 4);
    assert(close(wheel.parameters.corner_radius, 0.25F));
    assert(result.captures.size() == 2);
    assert(result.captures[0].lighting.point_lights.empty());
    assert(result.captures[1].lighting.point_lights.size() == 1);
    assert(result.lighting->point_lights.size() == 2);
    const auto& lamp = result.captures[1].lighting.point_lights.front();
    assert(close(lamp.position.x, 2) && close(lamp.position.y, 4) && close(lamp.position.z, 4));
    assert(close(lamp.color.g, 136.0F / 255.0F) && close(lamp.range, 0.75F));
    assert(close(lamp.intensity, 2.5F));
    assert(close(result.lighting->point_lights.back().color.r, 0));
    assert(evaluate("8 times point-light add end cube add", model).ok());
}

void rejects_unbounded_primitive_parameters_atomically() {
    ModelDocument model;
    assert(evaluate("cube add", model));
    const auto check = [&](std::string_view source, std::string_view message) {
        const auto result = evaluate(source, model);
        assert(!result);
        assert(result.diagnostics.size() == 1);
        assert(result.diagnostics.front().message == message);
        assert(model.size() == 1);
        assert(model.parts().front().primitive == Primitive::Cube);
    };
    check("beveled-cylinder 65 sides add", "'sides' expects a count in [3,64]");
    check("beveled-cylinder 0 bevel-segments add", "'bevel-segments' expects a count in [1,8]");
    check("beveled-cylinder 0.6 corner-radius add", "'corner-radius' expects a radius in (0,0.5]");
    check("sphere add point-light 0 range add", "'range' expects a number in [0.001,256]");
    check("point-light 17 intensity add", "'intensity' expects a number in [0,16]");
    check("point-light 2 0 0 color add", "point-light color channels must be in [0,1]");
    check("point-light 0 0 0 rotation add", "'rotation' does not apply to point-light");
    check("cube 1 range add", "'range' expects: point-light number");
    check("9 times point-light add end", "point-light limit exceeded (8)");
    check("torus 2 sides add", "'sides' expects a count in [3,64]");
    check("sphere 65 rings add", "'rings' expects a count in [3,64]");
    check("rounded-box 9 bevel-segments add",
          "'bevel-segments' expects a count in [1,8]");
    check("cube 8 sides add", "'sides' has no effect on cube");
    check("sphere 8 sides add", "'sides' has no effect on sphere");
    check("capsule 8 rings add", "'rings' has no effect on capsule");
    check("pipe 0.2 top-radius add", "'top-radius' has no effect on pipe");
    check("rounded-box 0.51 corner-radius add",
          "'corner-radius' expects a radius in (0,0.5]");
    check("cube 0.2 corner-radius add", "'corner-radius' has no effect on cube");
    check("cube 1.1 emission add", "'emission' expects a number in [0,1]");
    check("2 occlusion cube add", "'occlusion' expects a number in [0,1]");
    check("-0.1 cast-shadow cube add", "'cast-shadow' expects a number in [0,1]");
    check("torus 0 tube-radius add", "'tube-radius' requires a positive radius");
    const auto located = evaluate("cube 8 sides add", model);
    assert(located.diagnostics.front().line == 1);
    assert(located.diagnostics.front().column == 8);
    check("cube 17 0 radial-add",
          "'radial-add' expects a non-zero angle in [-360,360]");
    check("cube 0 2 1 planar-add", "'planar-add' expects a count in [1,16]");
}

void evaluates_per_part_transparency() {
    ModelDocument model;
    const auto result = evaluate(
        "cube \"frame\" name opaque add "
        "sphere \"lens\" name 0.35 opacity alpha-blend add "
        "plane \"mask\" name 0.5 opacity cutout add", model);
    assert(result.ok());
    assert(model.size() == 3);
    assert(model.parts()[0].blend == BlendMode::Opaque);
    assert(close(model.parts()[0].opacity, 1.0F));
    assert(model.parts()[1].blend == BlendMode::AlphaBlend);
    assert(close(model.parts()[1].opacity, 0.35F));
    assert(model.parts()[2].blend == BlendMode::Cutout);
    assert(close(model.parts()[2].opacity, 0.5F));

    const auto invalid = evaluate("cube 1.1 opacity add", model);
    assert(!invalid);
    assert(invalid.diagnostics.front().message ==
           "'opacity' expects a number in [0,1]");
    assert(model.size() == 3);
}

void evaluates_per_part_material_settings() {
    ModelDocument model;
    const auto result = evaluate(R"(
cube "metal" name 0.8 metallic 0.25 roughness 0.5 specular add
sphere "default" name add
)", model);
    assert(result.ok());
    assert(model.size() == 2);
    assert((model.parts()[0].material_override ==
            std::optional<MaterialStyle>{MaterialStyle{0.8F, 0.25F, 0.5F, 1.0F}}));
    assert(!model.parts()[1].material_override.has_value());

    const auto check_invalid = [&](std::string_view source) {
        const auto invalid = evaluate(source, model);
        assert(!invalid);
        assert(invalid.diagnostics.size() == 1);
        assert(invalid.diagnostics.front().message.find("expects a number in [0,1]") !=
               std::string::npos);
        assert(model.size() == 2);
        assert(model.parts()[0].name == "metal");
    };
    check_invalid("cube -0.1 metallic add");
    check_invalid("cube 1.1 roughness add");
    check_invalid("cube 2 specular add");
}

void evaluates_flattened_components_atomically() {
    ModelDocument model;
    const auto result = evaluate(R"(
: wheel
  cylinder
    0 0 0 position
    0.3 0.18 0.3 scale
    "#1f2937" color
    "wheel" name
    add
;
component wheel

wheel
  2 0 0 position
  1 1 1 scale
  add
)", model);
    assert(result.ok());
    assert(model.size() == 1);
    assert(model.parts().front().name == "wheel");
    assert(model.parts().front().transform.position == (Vec3{2.0F, 0.0F, 0.0F}));
    assert(model.parts().front().transform.scale == (Vec3{0.3F, 0.18F, 0.3F}));

    const auto nested = evaluate(R"(
: pin cube "pin" name add ;
component pin
: assembly
  pin 1 0 0 position add
  pin -1 0 0 position add
;
component assembly
assembly 2 3 4 scale add
)", model);
    assert(nested);
    assert(model.size() == 2);
    assert(model.parts()[0].name == "pin");
    assert(model.parts()[0].transform.position == (Vec3{2.0F, 0.0F, 0.0F}));
    assert(model.parts()[1].transform.position == (Vec3{-2.0F, 0.0F, 0.0F}));
    assert(model.parts()[0].transform.scale == (Vec3{2.0F, 3.0F, 4.0F}));
}

void derives_bounded_hex_colors() {
    ModelDocument model;
    const auto result = evaluate(R"(
"#ff0000" "#0000ff" 0.5 mix constant purple
"#ff0000" 0.5 lighten constant red-light
"#ff0000" 0.5 darken constant red-dark
"#ff0000" 2 lighten constant clamped-light
"#ff0000" -1 darken constant clamped-dark
cube purple color add
cube red-light color add
cube red-dark color add
cube clamped-light color add
cube clamped-dark color add
)", model);
    assert(result.ok());
    assert(model.size() == 5);
    assert(model.parts()[0].color == (Color{128.0F / 255.0F, 0.0F,
                                            128.0F / 255.0F, 1.0F}));
    assert(model.parts()[1].color == (Color{1.0F, 128.0F / 255.0F,
                                            128.0F / 255.0F, 1.0F}));
    assert(model.parts()[2].color == (Color{128.0F / 255.0F, 0.0F, 0.0F, 1.0F}));
    assert(model.parts()[3].color == (Color{1.0F, 1.0F, 1.0F, 1.0F}));
    assert(model.parts()[4].color == (Color{1.0F, 0.0F, 0.0F, 1.0F}));

    const auto invalid = evaluate("\"not-a-color\" 0.5 lighten", model);
    assert(!invalid);
    assert(invalid.diagnostics.front().message ==
           "'lighten' expects #RRGGBB or #RRGGBBAA color");
    assert(model.size() == 5);
}

void evaluates_imports_once_and_watches_dependencies() {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto root = std::filesystem::temp_directory_path() /
                      ("3dshit-import-" + std::to_string(nonce));
    const auto component_dir = root / "components";
    const auto component = component_dir / "badge.3dshit";
    const auto source = root / "palette.3dshit";
    std::filesystem::create_directories(component_dir);
    {
        std::ofstream output(component);
        output << ": badge cube \"base\" name \"#ef4444\" color add ;\n"
                  "component badge\n";
    }
    {
        std::ofstream output(source);
        output << "import \"components/badge.3dshit\"\n"
                  "import \"components/./badge.3dshit\"\n"
                  ": badge sphere \"override\" name \"#3b82f6\" color add ;\n"
                  "component badge\n"
                  "badge add\n";
    }
    ModelDocument model;
    const auto result = Interpreter{}.evaluate_file(source, model);
    assert(result.ok());
    assert(model.size() == 1);
    assert(model.parts().front().primitive == Primitive::Sphere);
    assert(result.dependencies.size() == 2);
    assert(result.warnings.size() == 1);
    assert(result.warnings.front().find("component 'badge'") != std::string::npos);

    FileWatcher watcher(source);
    assert(watcher.poll());
    watcher.set_paths(result.dependencies);
    assert(!watcher.poll());
    {
        std::ofstream output(component);
        output << ": badge cone \"changed\" name \"#8b5cf6\" color add ;\n"
                  "component badge\n";
    }
    const auto changed = watcher.poll();
    assert(changed && changed->path == std::filesystem::weakly_canonical(component));

    {
        std::ofstream output(source);
        output << "import \"components/missing.3dshit\"\n badge add\n";
    }
    const auto failed = Interpreter{}.evaluate_file(source, model);
    assert(!failed);
    assert(model.size() == 1);
    assert(model.parts().front().primitive == Primitive::Sphere);
    std::filesystem::remove_all(root);
}

void records_scripted_capture_checkpoints_atomically() {
    ModelDocument model;
    const auto result = evaluate(
        "cube add frame-fit anchor-bottom 1.5 frame-padding capture "
        "10 2 8 camera-position 0 0 3 camera-target capture", model);
    assert(result.ok());
    assert(result.captures.size() == 2);
    assert(result.captures[0].model.size() == 1);
    assert(result.captures[1].model.size() == 1);
    assert(result.captures[0].framing.fit);
    assert(result.captures[0].framing.anchor == AssetAnchor::BottomCenter);
    assert(close(result.captures[0].framing.padding, 1.5F));
    assert(result.captures[1].camera.position == (Vec3{10.0F, 2.0F, 8.0F}));
    assert(result.captures[1].camera.target == (Vec3{0.0F, 0.0F, 3.0F}));

    const auto failed = evaluate("cube add capture unknown", model);
    assert(!failed);
    assert(failed.captures.empty());
    assert(model.size() == 1);
}

void reports_parse_and_stack_errors() {
    ModelDocument model;
    auto unterminated = evaluate("cube \"oops", model);
    assert(!unterminated);
    assert(unterminated.diagnostics[0].line == 1);
    assert(unterminated.diagnostics[0].column == 6);

    auto underflow = evaluate("1 2 position", model);
    assert(!underflow);
    assert(underflow.diagnostics[0].column == 5);

    auto pivot_underflow = evaluate("cube 1 2 pivot", model);
    assert(!pivot_underflow);
    assert(pivot_underflow.diagnostics[0].column == 10);

    auto unfinished = evaluate("cube", model);
    assert(!unfinished);

    auto dup_underflow = evaluate("dup", model);
    assert(!dup_underflow);
    assert(dup_underflow.diagnostics[0].message == "'dup' requires a value");
}

void enforces_limits_and_validation() {
    ModelDocument model;
    Interpreter tiny({3, 2, 1, 4});
    assert(!tiny.evaluate("cube add cube add", model));
    assert(!tiny.evaluate("\"12345\"", model));
    assert(!tiny.evaluate("1 2 3", model));
    assert(!evaluate("cube 2 0 0 color add", model));

    Interpreter shallow({8, 1, 1, 4});
    const auto duplicated = shallow.evaluate("cube dup add add", model);
    assert(!duplicated);
    assert(duplicated.diagnostics[0].message == "stack limit exceeded");

    InterpreterLimits source_limits;
    source_limits.max_source_bytes = 4;
    const auto too_large = Interpreter(source_limits).evaluate("cube add", model);
    assert(!too_large);
    assert(too_large.diagnostics.size() == 1);
    assert(too_large.diagnostics[0].message == "source limit exceeded");

    Part invalid_pivot;
    invalid_pivot.transform.pivot.x = std::numeric_limits<float>::infinity();
    ModelDocument invalid_model;
    invalid_model.add(invalid_pivot);
    const auto diagnostics = invalid_model.validate();
    assert(diagnostics.size() == 1);
    assert(diagnostics[0].message == "transform contains a non-finite value");
}

void cancellation_is_atomic() {
    ModelDocument model;
    assert(evaluate("cube add", model));

    CancellationToken cancellation;
    cancellation.request_cancel();
    const auto result = Interpreter{}.evaluate("sphere add", model, cancellation);
    assert(!result);
    assert(result.diagnostics.size() == 1);
    assert(result.diagnostics[0].message == "evaluation cancelled");
    assert(model.size() == 1);
    assert(model.parts().front().primitive == Primitive::Cube);
}

void file_watcher_reloads_immediately() {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() /
        ("3dshit-watcher-" + std::to_string(nonce) + ".3dshit");
    const std::filesystem::path replacement = path.string() + ".replacement";

    {
        std::ofstream output(path);
        output << "cube add\n";
    }
    FileWatcher watcher(path);
    const auto initial = watcher.poll();
    assert(initial && initial->contents == "cube add\n");
    assert(!watcher.poll());

    {
        std::ofstream output(path);
        output << "sphere add\n";
    }
    const auto changed = watcher.poll();
    assert(changed && changed->contents == "sphere add\n");

    {
        std::ofstream output(replacement);
        output << "cone add\n";
    }
    std::filesystem::rename(replacement, path);
    const auto replaced = watcher.poll();
    assert(replaced && replaced->contents == "cone add\n");

    std::filesystem::remove(path);
}

void complex_examples_evaluate() {
    const auto load = [](const std::filesystem::path& path,
                         EvaluationResult* captured_result = nullptr) {
        std::ifstream input(path);
        assert(input);
        const std::string source{std::istreambuf_iterator<char>(input),
                                 std::istreambuf_iterator<char>()};
        ModelDocument model;
        const EvaluationResult result = evaluate(source, model);
        if (!result.ok()) {
            for (const Diagnostic& diagnostic : result.diagnostics) {
                std::cerr << path << ':' << diagnostic.line << ':' << diagnostic.column
                          << ": " << diagnostic.message << '\n';
            }
        }
        assert(result.ok());
        if (captured_result) *captured_result = result;
        return model;
    };
    const auto check = [&load](const std::filesystem::path& path,
                               std::size_t expected_parts) {
        const ModelDocument model = load(path);
        assert(model.size() == expected_parts);
    };

    check("docs/examples/basics/castle.3dshit", 27);
    check("docs/examples/language/arithmetic-garden.3dshit", 15);
    check("docs/examples/language/repetition-staircase.3dshit", 13);
    check("docs/examples/basics/starfighter.3dshit", 23);
    check("docs/examples/basics/spiral-tower.3dshit", 18);
    check("development/verification/versioned-signal.3dshit", 8);
    check("docs/examples/live-reload/live-reload-signal.3dshit", 3);
    const ModelDocument complex_repeat = load("development/verification/complex-repeat.3dshit");
    assert(complex_repeat.size() == 260);
    assert(complex_repeat.parts().front().primitive == Primitive::Plane);
    assert(complex_repeat.parts().front().name == "ground");
    assert(complex_repeat.parts()[1].primitive == Primitive::Cube);
    assert(complex_repeat.parts()[1].group_path ==
           std::vector<std::string>{"repeat-run"});
    assert(complex_repeat.parts()[256].primitive == Primitive::Cube);
    assert(complex_repeat.parts()[257].primitive == Primitive::Cylinder);
    assert(complex_repeat.parts()[257].name == "start-marker");
    assert(complex_repeat.parts()[258].primitive == Primitive::Cone);
    assert(complex_repeat.parts()[258].name == "guide-marker");
    assert(complex_repeat.parts().back().primitive == Primitive::Sphere);
    assert(complex_repeat.parts().back().name == "end-marker");
    assert(complex_repeat.parts().front().transform.rotation.y == 11.0F);
    assert(complex_repeat.parts().front().transform.pivot.x == 0.12F);
    assert(complex_repeat.parts()[1].transform.rotation.x == 4.0F);
    assert(complex_repeat.parts()[1].transform.pivot == (Vec3{0.04F, 0.01F, -0.02F}));
    assert(complex_repeat.parts()[1].color != complex_repeat.parts()[65].color);
    assert(complex_repeat.parts()[65].color != complex_repeat.parts()[129].color);
    assert(complex_repeat.parts()[129].color != complex_repeat.parts()[193].color);
    assert(complex_repeat.parts()[257].transform.rotation != Vec3{});
    assert(complex_repeat.parts()[258].transform.rotation != Vec3{});
    assert(complex_repeat.parts()[259].transform.rotation != Vec3{});
    for (const Part& part : complex_repeat.parts()) {
        assert((part.transform.scale != Vec3{1.0F, 1.0F, 1.0F}));
        assert(part.color.a > 0.0F);
    }
    for (std::size_t index = 1; index <= 256; ++index) {
        assert(complex_repeat.parts()[index].id == index + 1);
        assert(complex_repeat.parts()[index].primitive == Primitive::Cube);
        assert(complex_repeat.parts()[index].group_path ==
               std::vector<std::string>{"repeat-run"});
    }
    EvaluationResult camera_result;
    const ModelDocument camera_study =
        load("development/verification/fixed-orthographic-blocks.3dshit", &camera_result);
    assert(camera_result.camera_mode == ViewportCameraMode::FixedOrthographic);
    assert(camera_study.size() == 13);
    const Part& camera_ground = camera_study.parts()[0];
    assert(camera_ground.primitive == Primitive::Plane);
    assert(camera_ground.name == "ground");
    assert(camera_ground.transform.position == (Vec3{0.0F, -0.58F, 0.0F}));
    assert(camera_ground.transform.scale == (Vec3{7.0F, 0.12F, 5.0F}));
    assert(close(camera_ground.color.r, 23.0F / 255.0F));
    const Part& left = camera_study.parts()[1];
    assert(left.primitive == Primitive::Cube && left.name == "left-step");
    assert(left.transform.position == (Vec3{-2.05F, -0.28F, 0.0F}));
    assert(left.transform.scale == (Vec3{0.72F, 0.75F, 0.72F}));
    assert(close(left.color.b, 248.0F / 255.0F));
    const Part& right = camera_study.parts()[12];
    assert(right.primitive == Primitive::Cube && right.name == "right-step");
    assert(close(right.transform.position.x, 2.05F));
    assert(close(right.transform.position.y, 1.32F));
    assert(close(right.transform.position.z, -1.05F));
    assert(right.transform.scale == (Vec3{0.72F, 1.65F, 0.72F}));
    assert(close(right.color.r, 245.0F / 255.0F));
    EvaluationResult perspective_result;
    const ModelDocument perspective_study =
        load("development/verification/fixed-perspective-blocks.3dshit", &perspective_result);
    assert(perspective_result.camera_mode == ViewportCameraMode::FixedPerspective);
    assert(perspective_study.size() == camera_study.size());
    assert(perspective_study.parts()[0].name == camera_ground.name);
    assert(perspective_study.parts()[0].transform == camera_ground.transform);
    assert(perspective_study.parts()[12].name == right.name);
    assert(perspective_study.parts()[12].transform == right.transform);
    const ModelDocument parade = load("development/verification/conditional-parade.3dshit");
    assert(parade.size() == 9);
    const Part& ground = parade.parts()[0];
    assert(ground.primitive == Primitive::Plane);
    assert(ground.name == "parade-ground");
    assert(ground.transform.position == (Vec3{2.5F, -0.55F, 0.0F}));
    assert(ground.transform.scale == (Vec3{6.4F, 0.15F, 2.6F}));
    assert(close(ground.color.r, 23.0F / 255.0F));
    assert(close(ground.color.g, 32.0F / 255.0F));
    assert(close(ground.color.b, 51.0F / 255.0F));
    for (std::size_t index = 0; index < 8; ++index) {
        const Part& figure = parade.parts()[index + 1];
        const Primitive expected_primitive = index == 0 ? Primitive::Sphere
            : index == 1 ? Primitive::Cone : Primitive::Cube;
        const std::string expected_name = index == 0 ? "leader"
            : index == 1 ? "guide" : "column";
        assert(figure.primitive == expected_primitive);
        assert(figure.name == expected_name);
        assert(close(figure.transform.position.x, static_cast<float>(index) * 0.72F));
        assert(close(figure.transform.position.y, 0.35F));
        assert(close(figure.transform.position.z, -0.1F));
        assert(figure.transform.scale == (Vec3{0.7F, 0.7F, 0.7F}));
        const Color expected_color = index == 0
            ? Color{244.0F / 255.0F, 63.0F / 255.0F, 94.0F / 255.0F, 1.0F}
            : index == 1
                ? Color{251.0F / 255.0F, 191.0F / 255.0F, 36.0F / 255.0F, 1.0F}
                : Color{56.0F / 255.0F, 189.0F / 255.0F, 248.0F / 255.0F, 1.0F};
        assert(close(figure.color.r, expected_color.r));
        assert(close(figure.color.g, expected_color.g));
        assert(close(figure.color.b, expected_color.b));
        assert(close(figure.color.a, expected_color.a));
    }

    const ModelDocument robot = load("development/verification/grouped-robot.3dshit");
    assert(robot.size() == 6);
    const std::vector<std::pair<std::string, std::vector<std::string>>>
        expected_robot_parts{
            {"torso", {"robot", "body"}},
            {"head", {"robot", "body"}},
            {"left-arm", {"robot", "arms"}},
            {"right-arm", {"robot", "arms"}},
            {"left-leg", {"robot", "legs"}},
            {"right-leg", {"robot", "legs"}},
        };
    for (std::size_t index = 0; index < expected_robot_parts.size(); ++index) {
        assert(robot.parts()[index].name == expected_robot_parts[index].first);
        assert(robot.parts()[index].group_path == expected_robot_parts[index].second);
    }

    const ModelDocument constants = load("development/verification/constants-staircase.3dshit");
    assert(constants.size() == 14);
    const Part& base = constants.parts().front();
    assert(base.name == "base");
    assert(base.transform.scale == (Vec3{9.0F, 0.25F, 4.0F}));
    assert(close(base.color.r, 23.0F / 255.0F));
    assert(close(base.color.g, 32.0F / 255.0F));
    assert(close(base.color.b, 51.0F / 255.0F));

    const Part& first_step = constants.parts()[1];
    assert(first_step.transform.position == (Vec3{-3.5F, 0.2F, -0.9F}));
    assert(close(first_step.color.r, 56.0F / 255.0F));
    assert(close(first_step.color.g, 189.0F / 255.0F));
    assert(close(first_step.color.b, 248.0F / 255.0F));

    const Part& last_step = constants.parts()[12];
    assert(close(last_step.transform.position.x, 3.65F));
    assert(close(last_step.transform.position.y, 3.28F));
    assert(close(last_step.transform.position.z, 0.86F));
    assert(close(last_step.transform.rotation.y, 33.0F));

    const Part& goal = constants.parts().back();
    assert(goal.name == "goal");
    assert(goal.transform.position == (Vec3{3.65F, 3.6F, 0.86F}));
    assert(close(goal.color.r, 251.0F / 255.0F));
    assert(close(goal.color.g, 191.0F / 255.0F));
    assert(close(goal.color.b, 36.0F / 255.0F));

    EvaluationResult lighting_result;
    const ModelDocument lighting = load("development/verification/lighting-study.3dshit",
                                        &lighting_result);
    assert(lighting.size() == 7);
    assert(lighting_result.lighting.has_value());
    assert(close(lighting_result.lighting->intensity, 0.82F));
    assert(close(lighting_result.lighting->direction.x, 0.423999F));
    assert(close(lighting_result.lighting->direction.y, 0.847998F));
    assert(close(lighting_result.lighting->direction.z, 0.317999F));
}

} // namespace

void evaluation_worker_tests();

int main() {
    catalog_exposes_each_builtin_once();
    evaluates_every_primitive_and_properties();
    evaluation_is_fresh_and_atomic();
    selects_viewport_camera_modes_atomically();
    classifies_and_bounds_viewport_camera_state();
    selects_viewport_lighting_atomically();
    stores_renderer_independent_material_metadata();
    versions_the_language_explicitly_and_compatibly();
    accepts_explicit_transaction_markers();
    duplicates_unfinished_parts_independently();
    evaluates_reusable_definitions();
    evaluates_numeric_arithmetic();
    evaluates_stack_words_and_logic();
    rejects_invalid_stack_words_and_logic_atomically();
    rejects_invalid_arithmetic_atomically();
    evaluates_bounded_repetition();
    rejects_invalid_or_unbounded_repetition_atomically();
    evaluates_nested_conditionals();
    rejects_malformed_conditionals_atomically();
    rejects_invalid_or_unbounded_definitions();
    evaluates_parameterized_components_and_rotated_children();
    preserves_cone_top_radius_in_model();
    supports_deterministic_introspection();
    evaluates_scoped_constants();
    rejects_invalid_constants_atomically();
    evaluates_nested_part_groups();
    rejects_invalid_or_unbounded_groups_atomically();
    evaluates_parameterized_primitives_and_symmetry();
    cylinder_and_light_snapshots();
    rejects_unbounded_primitive_parameters_atomically();
    evaluates_per_part_transparency();
    evaluates_per_part_material_settings();
    evaluates_flattened_components_atomically();
    evaluates_reusable_component_with_redefined_palette();
    derives_bounded_hex_colors();
    evaluates_imports_once_and_watches_dependencies();
    records_scripted_capture_checkpoints_atomically();
    reports_parse_and_stack_errors();
    enforces_limits_and_validation();
    cancellation_is_atomic();
    file_watcher_reloads_immediately();
    evaluation_worker_tests();
    complex_examples_evaluate();
    std::cout << "interpreter tests passed\n";
}
