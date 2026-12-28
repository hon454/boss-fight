# Builds the dragon's skin and eyes (Q-107, Q-108, Q-113, Q-118): its textures, the skin nodes of M_Dragon and the values of its two instances.
# Three steps. The first and the last run in the editor with Tools\Editor.ps1 python, the second with system Python:
#   1. exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/DragonSkin/build_dragon_skin.py', encoding='utf-8').read())
#      result = export_dragon_skin()
#   2. python SourceArt/Authoring/DragonSkin/make_dragon_skin_textures.py
#      python SourceArt/Authoring/DragonSkin/make_dragon_wounds.py
#   3. the exec line again, then: result = build_dragon_skin()
# To change only the values of the material, run step 3 with build_dragon_skin(textures=False). A list of names imports only those textures.
# The pictures between the steps stay in context/out/build_dragon_skin/. Content/Fab/UltimateDragonBoss stays as it is.
# The skin of M_Dragon: stains on the color, then brightness, then tiled detail for close range by the part of the body. A second, larger
# layer of scales lies where the sculpted skin is flat, and it stays at a distance. The wings are Two Sided Foliage, so light shines through.
# build_dragon_camera_fade.py links the color, the emissive and the specular of the same material. The skin color goes between the texture
# and the nodes of the camera fade, and the camera fade links its specular to the skin's node when there is one. So the two scripts
# can run in any order, and again. Every run removes the skin's own nodes and makes them anew. The inside of the body reads the skin color
# too, but its flat share is INSIDE_SKIN in that script.
# The eyes: a clear iris that glows a little and a black pupil. Both eyes share one circle of the UVs of the body. The switch Eyes is on in
# MI_Dragon_Body only, so the wings do not pay for it. The glow goes in before the camera fade, so it leaves with the head.
# The wounds (Q-112): the dragon loses its scales in two stages. The switch Wounds is on in MI_Dragon_Body only. Two scalars are custom primitive
# data that UBFBossWoundComponent sets on the mesh by their names: Wound Level, 0 whole, 0.5 half, 1 severe, and Eyes Out, 0 alive, 1 without
# light. When they change is in DA_Dragon_Wounds, which this script makes and gives to BP_Dragon.
import json
import os
import unreal

exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/DragonCameraFade/build_dragon_camera_fade.py', encoding='utf-8').read())

SKIN_MESH = '/Game/Fab/UltimateDragonBoss/Meshes/SK_Dragon'
SKIN_SOURCE = '/Game/Fab/UltimateDragonBoss/Textures/'
SKIN_TEXTURES = '/Game/_BossFight/Dragon/Textures'
SKIN_OUTPUT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'context/out/build_dragon_skin/'
SKIN_PARTS = ('Body', 'Wing')
# The user chose the first three on 2026-12-27 from pictures (Q-046), and the look of the rest (Q-108).
SKIN_VALUES = {
    'Skin Brightness': 1.3, 'Skin Dark Curve': 0.75, 'Skin Specular': 0.8,
    # 1 leaves the color texture as it is. Horn Brightness works on the bone in A of _Surface. The user chose this look (Q-118).
    'Horn Brightness': 1.0, 'Color Strength': 1.0,
    'Stain Strength': 1.0, 'Wing Transmission': 1.0,
    # Tiles across the whole UV range. About 23 m of body fit in it.
    'Detail Scale Tiles': 30.0, 'Detail Leather Tiles': 30.0, 'Detail Horn Tiles': 20.0, 'Large Scale Tiles': 7.0,
    'Detail Scale Strength': 1.0, 'Detail Leather Strength': 1.1, 'Detail Horn Strength': 0.8, 'Large Scale Strength': 1.3,
    'Detail Roughness': 0.55, 'Detail Color': 1.0,
    'Detail Fade Start': 600.0, 'Detail Fade End': 3200.0,
    # The user chose these from pictures (Q-113). Pupil Specular is the share of Eye Specular the pupil keeps: a bright floor or sky makes it gray.
    'Eye Glow': 0.5, 'Eye Color': 1.1, 'Eye Color Dead': 0.15, 'Eye Roughness': 0.08, 'Eye Specular': 0.25, 'Eye Pupil Specular': 0.2,
}
EYE_SWITCH = 'Eyes'
EYE_GLOW_TINT = (1.0, 0.60, 0.30)
# How much of the bumps lost at a distance goes to the roughness. At 1 the scales lose their shine at 17 m.
SURFACE_COMPOSITE_POWER = 0.5
WING_TINT = (1.10, 0.54, 0.30)
# Set in the instances even where they equal the material's, so that they are ready to tune there.
TUNED_IN_INSTANCES = {'Body': ('Horn Brightness', 'Color Strength', 'Eye Glow'), 'Wing': ('Horn Brightness', 'Color Strength')}
# Parameter: (texture, sampler). %s is Body or Wing.
SKIN_SAMPLES = {
    'BaseColor': ('T_Dragon_%s_C', 'COLOR'), 'Normal': ('T_Dragon_%s_N', 'NORMAL'), 'Skin Surface': ('T_Dragon_%s_Surface', 'MASKS'),
    'Skin Parts': ('T_Dragon_%s_Parts', 'LINEAR_COLOR'), 'Skin Stains': ('T_Dragon_%s_Stains', 'LINEAR_COLOR'),
}
# The wings keep the glow of the original.
GLOW_TEXTURES = {'Body': SKIN_TEXTURES + '/T_Dragon_Body_E', 'Wing': SKIN_SOURCE + 'T_Dragon_Wing_EM'}
DETAIL_SAMPLES = {'Detail Scale': 'T_Dragon_Detail_Scale', 'Detail Leather': 'T_Dragon_Detail_Leather', 'Detail Horn': 'T_Dragon_Detail_Horn'}

# Mean height of the tiles. The roughness and the color move around it, so the detail keeps the brightness.
DETAIL_MEAN = '.55'
# XY: tilt of the normal. Z: height.
DETAIL_CODE = '''float near = saturate((DetailFadeEnd - Depth) / (DetailFadeEnd - DetailFadeStart));
near *= near;
float scale = Parts.g, leather = saturate(Parts.b + Membrane), horn = Parts.r;
float2 tilt = near * ((Scale.xy * 2 - 1) * scale * DetailScaleStrength + (Leather.xy * 2 - 1) * leather * DetailLeatherStrength + (Horn.xy * 2 - 1) * horn * DetailHornStrength);
float sum = scale + leather + horn;
float height = near * saturate(sum) * ((Scale.z * scale + Leather.z * leather + Horn.z * horn) / max(sum, .01) - MEAN);
float large = Flat * LargeScaleStrength;
return float3(tilt + (LargeScale.xy * 2 - 1) * large, height + (LargeScale.z - MEAN) * large * .5);'''.replace('MEAN', DETAIL_MEAN)
# The stains must be the same as stain() in make_dragon_skin_textures.py, which keeps the mean brightness.
SKIN_COLOR_CODE = '''const float3 weights = float3(.2126, .7152, .0722);
Color = max(0, lerp(dot(Color, weights), Color, ColorStrength)) * lerp(1, HornBrightness, Bone);
float3 stain = Stains * StainStrength;
Color = lerp(Color, dot(Color, weights) * float3(1.05, 1, .93) * 1.5 + .034, stain.r * .85);
Color = lerp(Color, Color * float3(.55, .5, .48), stain.g * .85);
Color = lerp(Color, Color * float3(1.5, .85, .55), stain.b * .8);
float luminance = max(dot(Color, weights), 1e-4);
Color = saturate(Color * SkinBrightness * max(1, pow(luminance / .2, SkinDarkCurve - 1)));
return saturate(Color * (1 + Detail.z * DetailColor));'''
SKIN_NORMAL_CODE = 'return normalize(float3(Normal.xy + Detail.xy * max(Normal.z, .3), Normal.z));'
SKIN_ROUGHNESS_CODE = 'return clamp(Roughness + dot(Stains, float3(.22, -.24, .1)) * StainStrength - Detail.z * DetailRoughness, .1, 1);'
SKIN_SPECULAR_CODE = 'return SkinSpecular * Scale * 2;'
# The inside of the body, which the camera fade shows, takes no light.
SKIN_TRANSMISSION_CODE = 'return Side < 0 ? 0 : saturate(Color * WingTint * WingTransmission * Membrane);'

# X: the eyeball. Y: the iris inside it. Circles in the UVs of the body, measured on the mesh and on the color texture.
EYE_MASK_CODE = '''float2 p = frac(UV);
return float2(1 - smoothstep(.0398, .0404, length(p - float2(.0408, .0410))), 1 - smoothstep(.0225, .0305, length(p - float2(.0393, .0409))));'''
# 0 in the pupil, 1 on the iris. Paint is the color before the skin nodes, which would lift the black of the pupil.
EYE_IRIS_CODE = 'float iris = smoothstep(.015, .10, dot(Paint, float3(.2126, .7152, .0722)));\n'
EYE_COLOR_CODE = EYE_IRIS_CODE + 'return lerp(Skin, Paint * lerp(EyeColor, EyeColorDead, EyesOut) * lerp(.15, 1, iris), Mask.x);'
EYE_GLOW_CODE = EYE_IRIS_CODE + 'return lerp(Skin, Paint * EyeGlowTint * iris * Mask.y * EyeGlow * (1 - EyesOut), Mask.x);'
# The specular is multiplied by the camera fade's own (SPECULAR) after this.
EYE_SPECULAR_CODE = EYE_IRIS_CODE + 'return lerp(Skin, EyeSpecular / %s * lerp(EyePupilSpecular, 1, iris), Mask.x);' % SPECULAR
EYE_ROUGHNESS_CODE = 'return lerp(Skin, EyeRoughness, Mask.x);'
# The eye of the normal map is rough and breaks the reflection into dots.
EYE_NORMAL_CODE = 'return normalize(lerp(Skin, float3(0, 0, 1), Mask.x));'

WOUND_SWITCH, WOUND_TEXTURE, WOUND_LEVEL, WOUND_PRIMITIVE_DATA_INDEX = 'Wounds', 'Wound Mask', 'Wound Level', 1
WOUND_PICTURE = 'T_Dragon_Wounds'
EYES_OUT, EYES_OUT_PRIMITIVE_DATA_INDEX = 'Eyes Out', 2
# Linear colors and strengths. The user chose torn scales from four drafts (2026-12-28). Wound Severe Tint is on the flesh at Wound Level 1
# and not at 0.5: from afar the red of the draft was too much there.
WOUND_VALUES = {
    'Wound Rim': (0.030, 0.007, 0.006), 'Wound Flesh': (0.17, 0.030, 0.024), 'Wound Deep': (0.12, 0.014, 0.011), 'Wound Soak Color': (0.030, 0.0035, 0.003), 'Wound Severe Tint': (0.50, 0.80, 0.80),
    'Wound Depth': 1.5, 'Wound Grain': 1.0, 'Wound Soak': 0.6, 'Wound Lift': 0.18, 'Wound Relief': 1.0, 'Wound Roughness': 0.30, 'Wound Soak Roughness': 0.42,
}
# The user approved these, and chose from three takes the way the wounds spread (2026-12-28). Its time, reveal_seconds, was too short at 0.3 and too long at 2: The user chose 1.0 (2026-12-28, Q-133). A stage shows below its share of the max HP. Its value is 0.5 or 1, where WOUND_MASK_CODE ends a stage.
WOUND_SETTINGS, DRAGON_BLUEPRINT = 'DA_Dragon_Wounds', '/Game/_BossFight/Dragon/BP_Dragon'
WOUND_STAGES = ((0.65, 0.5), (0.30, 1.0))
WOUND_TIMES = {'reveal_seconds': 1.0, 'eyes_out_seconds': 2.0}
# Horns and spikes (Bone, Horn) take no wound. X: the wound, Y: the skin around it, above 0 where the level has opened them. Inside the wound Y - X is a noise, the grain of the flesh. ZW: tilt. The picture holds the body twice, because its left
# and its right share the UVs: make_dragon_wounds.py. SPAN there is the 1.2 here. On the way from one stage to the next (time, 0 to 1), the skin
# gets wet first and the scales come off after it, from the middle of the wound out and not everywhere at once. At 0, 0.5 and 1 only the mask counts.
# Just above 0 nothing may show yet, or the scales of the first wounds would lift and get wet in one frame: whole keeps them below Wound Lift.
# The derivatives come from the UVs before the jump between the halves.
WOUND_MASK_CODE = '''if (Level <= 0) return float4(-2, -2, 0, 0);
float2 share = float2(.5, 1);
float2 at = float2(frac(UV.x) + (RefPosition.x > 0 ? 1 : 0), frac(UV.y)) * share;
float2 fine = share * View.MaterialTextureDerivativeMultiply;
float4 mask = Texture2DSampleGrad(WoundMask, WoundMaskSampler, at, ddx(UV) * fine, ddy(UV) * fine);
float before = Level > .5 ? .5 : 0;
float time = saturate((Level - before) * 2);
float2 end = mask.rg * 1.2 - .7 + before;
float start = .4 * (1 - saturate(end.x * 2)) + .15 * (.5 + .5 * sin(dot(RefPosition, float3(.017, .011, .013))));
float soaked = smoothstep(start, start + .15, time);
float peeled = smoothstep(start + .08, start + .45, time);
float whole = before > 0 ? 0 : .2 * (1 - soaked);
float grain = end.y - end.x;
float wound = end.x - .5 * (1 - peeled) - .5 * peeled * (1 - peeled) * saturate(.5 - (grain - .1) * 1.6) - whole;
float skin = lerp(end.y - .5 * (1 - soaked) - whole, wound + grain, smoothstep(0, .05, wound));
return float4(float2(wound, skin) - 2 * max(Bone, Horn), mask.ba * 2 - 1);'''
WOUND_OPEN_CODE = 'float open = smoothstep(0, .05, Mask.x);\n'
WOUND_LIFT_CODE = 'float lifted = WoundLift > 0 ? smoothstep(-WoundLift, 0, Mask.x) * (1 - open) : 0;\n'
WOUND_SOAK_CODE = 'float soak = smoothstep(0, .16, Mask.y) * WoundSoak;\n'
WOUND_COLOR_CODE = WOUND_OPEN_CODE + WOUND_LIFT_CODE + WOUND_SOAK_CODE + '''float deep = saturate(Mask.x * WoundDepth / lerp(.45, 1, saturate(Level)));
float3 around = lerp(Skin, Skin * .30 + WoundSoakColor, soak) * (1 + 1.1 * lifted);
float3 flesh = lerp(lerp(WoundRim, WoundFlesh, smoothstep(.03, .20, deep)), WoundDeep, smoothstep(.40, .90, deep));
float grain = saturate(.5 + (Mask.y - Mask.x - .1) * 1.6);
flesh *= lerp(1, .3 + 1.6 * grain, WoundGrain) * lerp(1, WoundSevereTint, saturate(Level * 2 - 1));
return lerp(around, flesh, open);'''
WOUND_NORMAL_CODE = WOUND_OPEN_CODE + WOUND_LIFT_CODE + 'return normalize(float3(Skin.xy * (1 - .6 * open) + Mask.zw * WoundRelief * saturate(open + lifted), Skin.z));'
WOUND_ROUGHNESS_CODE = WOUND_OPEN_CODE + WOUND_SOAK_CODE + 'return lerp(lerp(Skin, WoundSoakRoughness, soak), WoundRoughness, open);'
WOUND_SPECULAR_CODE = WOUND_OPEN_CODE + 'return lerp(Skin, 1, open);'
# The wound has no glow of its own, and the one of the skin is gone with the scales.
WOUND_GLOW_CODE = WOUND_OPEN_CODE + 'return Skin * (1 - open);'


def export_dragon_skin():
    os.makedirs(SKIN_OUTPUT, exist_ok=True)
    first = lambda result, kind: next(r for r in (result if isinstance(result, tuple) else (result,)) if isinstance(r, kind))
    mesh = unreal.DynamicMesh()
    unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(unreal.load_asset(SKIN_MESH), mesh, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    queries, weights, materials = unreal.GeometryScript_MeshQueries, unreal.GeometryScript_BoneWeights, unreal.GeometryScript_Materials
    profile, rows = unreal.GeometryScriptBoneWeightProfile(), (list, unreal.Array)
    bones = {b.get_editor_property('index'): str(b.get_editor_property('name')) for b in first(weights.get_all_bones_info(mesh), rows)}
    vertices, bone, triangles, uvs, slots = [], [], [], [], []
    for i in range(queries.get_vertex_count(mesh)):
        p = first(queries.get_vertex_position(mesh, i), unreal.Vector)
        vertices.append([round(p.x, 3), round(p.y, 3), round(p.z, 3)])
        bone.append(max(first(weights.get_vertex_bone_weights(mesh, i, profile), rows), key=lambda w: w.get_editor_property('weight')).get_editor_property('bone_index'))
    for i in range(queries.get_num_triangle_i_ds(mesh)):
        t = first(queries.get_triangle_indices(mesh, i), unreal.IntVector)
        triangles.append([t.x, t.y, t.z])
        uvs.append([[round(uv.x, 6), round(uv.y, 6)] for uv in queries.get_triangle_u_vs(mesh, 0, i) if isinstance(uv, unreal.Vector2D)])
        slots.append(first(materials.get_triangle_material_id(mesh, i), int))
    with open(SKIN_OUTPUT + 'mesh.json', 'w', encoding='utf-8') as file:
        json.dump({'vertices': vertices, 'bones': [bones[i] for i in range(len(bones))], 'bone': bone, 'triangles': triangles, 'uvs': uvs, 'materials': slots}, file)
    for name in ('T_Dragon_Body', 'T_Dragon_Body_NM', 'T_Dragon_Body_EM', 'T_Dragon_Wing', 'T_Dragon_Wing_NM'):
        texture = unreal.load_asset(SKIN_SOURCE + name)
        task = unreal.AssetExportTask()
        for key, value in {'object': texture, 'filename': SKIN_OUTPUT + name + '.tga', 'automated': True, 'prompt': False, 'replace_identical': True, 'exporter': unreal.TextureExporterTGA()}.items():
            task.set_editor_property(key, value)
        if not unreal.Exporter.run_asset_export_task(task):
            raise RuntimeError('could not export ' + name)
    return {'vertices': len(vertices), 'triangles': len(triangles), 'folder': SKIN_OUTPUT}


def _import_skin_textures(only=None):
    compression, group = unreal.TextureCompressionSettings, unreal.TextureGroup
    original = unreal.load_asset(SKIN_SOURCE + 'T_Dragon_Body_EM')
    glow = tuple(original.get_editor_property(key) for key in ('srgb', 'compression_settings', 'lod_group'))
    kinds = {'_E': glow, '_C': (True, compression.TC_DEFAULT, group.TEXTUREGROUP_WORLD), '_N': (False, compression.TC_NORMALMAP, group.TEXTUREGROUP_WORLD_NORMAL_MAP),
             '_Surface': (False, compression.TC_MASKS, group.TEXTUREGROUP_WORLD)}
    names = ['T_Dragon_%s' % part + kind for part in SKIN_PARTS for kind in ('_C', '_N', '_Surface', '_Parts', '_Stains')] + ['T_Dragon_Body_E'] + list(DETAIL_SAMPLES.values()) + [WOUND_PICTURE]
    names = [name for name in names if not only or name in only]
    missing = [name for name in names if not os.path.exists(SKIN_OUTPUT + name + '.png')]
    if missing:
        raise RuntimeError('run make_dragon_skin_textures.py and make_dragon_wounds.py first, missing: ' + ', '.join(missing))
    for name in names:
        task = unreal.AssetImportTask()
        for key, value in {'filename': SKIN_OUTPUT + name + '.png', 'destination_path': SKIN_TEXTURES, 'destination_name': name, 'replace_existing': True, 'automated': True, 'save': False}.items():
            task.set_editor_property(key, value)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        texture = unreal.load_asset('%s/%s' % (SKIN_TEXTURES, name))
        if not texture:
            raise RuntimeError('could not import ' + name)
        srgb, compressed, lod_group = next((v for k, v in kinds.items() if name.endswith(k)), (False, compression.TC_BC7, group.TEXTUREGROUP_WORLD))
        for key, value in {'srgb': srgb, 'compression_settings': compressed, 'lod_group': lod_group, 'flip_green_channel': False}.items():
            texture.set_editor_property(key, value)
        if name.endswith('_Surface'):
            # Far away the scales are smaller than a texel of the normal map. The lost bumps make the roughness higher, or they would sparkle.
            texture.set_editor_property('composite_texture', unreal.load_asset('%s/%s' % (SKIN_TEXTURES, name.replace('_Surface', '_N'))))
            texture.set_editor_property('composite_texture_mode', unreal.CompositeTextureMode.CTM_NORMAL_ROUGHNESS_TO_GREEN)
            texture.set_editor_property('composite_power', SURFACE_COMPOSITE_POWER)
        unreal.EditorAssetLibrary.save_loaded_asset(texture, False)
    return names


class _SkinGraph:
    def __init__(self, material):
        self.material, self.count, self.parameters = material, 0, {}

    def node(self, cls, **values):
        made = MEL.create_material_expression(self.material, cls, -2400 + 300 * (self.count % 4), 1600 + 160 * (self.count // 4))
        self.count += 1
        for key, value in {'desc': SKIN_NOTE, **values}.items():
            made.set_editor_property(key, value)
        return made

    def parameter(self, name):
        if name not in self.parameters:
            self.parameters[name] = self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, group='Eyes' if name.startswith('Eye') else 'Skin', default_value=SKIN_VALUES[name])
        return self.parameters[name], ''

    def sample(self, name, texture, sampler, tiles=None):
        made = self.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=name, group='Skin',
                         texture=unreal.load_asset('%s/%s' % (SKIN_TEXTURES, texture)), sampler_type=getattr(unreal.MaterialSamplerType, 'SAMPLERTYPE_' + sampler))
        if tiles:
            uv = self.node(unreal.MaterialExpressionMultiply)
            _link(self.node(unreal.MaterialExpressionTextureCoordinate), '', uv, 'A')
            _link(*self.parameter(tiles), uv, 'B')
            _link(uv, '', made, 'UVs')
        return made

    def code(self, code, size, inputs, parameters=()):
        sources = {**inputs, **{name.replace(' ', ''): self.parameter(name) for name in parameters}}
        pins = []
        for name in sources:
            pin = unreal.CustomInput()
            pin.set_editor_property('input_name', name)
            pins.append(pin)
        made = self.node(unreal.MaterialExpressionCustom, code=code, output_type=getattr(unreal.CustomMaterialOutputType, 'CMOT_FLOAT%d' % size), inputs=pins)
        for name, (source, output) in sources.items():
            _link(source, output, made, name)
        return made

    def layer(self, name, code, size, skin, inputs, parameters=()):
        # The skin, or with the switch the skin and what lies on it. The skin stays the second input: _build_skin looks for it there.
        switch = self.node(unreal.MaterialExpressionStaticSwitchParameter, parameter_name=name, group='Eyes' if name == EYE_SWITCH else 'Wounds', default_value=False)
        _link(self.code(code, size, {'Skin': skin, **inputs}, parameters), '', switch, 'True')
        _link(*skin, switch, 'False')
        return switch

    def eyes(self, *arguments):
        return self.layer(EYE_SWITCH, *arguments)

    def wounds(self, code, size, skin, parameters=()):
        return self.layer(WOUND_SWITCH, code, size, skin, {'Mask': (self.wound_mask, ''), 'Level': (self.wound_level, '')}, parameters)

    def read_wounds(self, bone, horn):
        # The parameters of the wounds and the node that reads the mask.
        for name, value in WOUND_VALUES.items():
            color = isinstance(value, tuple)
            self.parameters[name] = self.node(unreal.MaterialExpressionVectorParameter if color else unreal.MaterialExpressionScalarParameter, parameter_name=name, group='Wounds',
                                              default_value=unreal.LinearColor(*value, 1.0) if color else value)
        level = self.wound_level = self.node(unreal.MaterialExpressionScalarParameter, parameter_name=WOUND_LEVEL, group='Wounds', default_value=0.0, use_custom_primitive_data=True, primitive_data_index=WOUND_PRIMITIVE_DATA_INDEX)
        texture = self.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name=WOUND_TEXTURE, group='Wounds',
                            texture=unreal.load_asset('%s/%s' % (SKIN_TEXTURES, WOUND_PICTURE)), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        position = self.node(unreal.MaterialExpressionVertexInterpolator)
        _link(self.node(unreal.MaterialExpressionPreSkinnedPosition), '', position, '')
        self.wound_mask = self.code(WOUND_MASK_CODE, 4, {'Level': (level, ''), 'UV': (self.node(unreal.MaterialExpressionTextureCoordinate), ''), 'RefPosition': (position, ''), 'WoundMask': (texture, ''), 'Bone': bone, 'Horn': horn})


def _build_skin(material):
    P = unreal.MaterialProperty
    fade, specular = _inside_nodes(material), MEL.get_material_property_input_node(material, P.MP_SPECULAR)
    own, own_output = specular, MEL.get_material_property_input_node_output_name(material, P.MP_SPECULAR)
    if specular and specular.get_editor_property('desc') == SKIN_NOTE:
        own = MEL.get_inputs_for_material_expression(material, specular)[0]
        own_output = MEL.get_input_node_output_name_for_material_expression(specular, own) if own else ''
    glow_source = fade['own_outside'] if fade else None
    glow = MEL.get_inputs_for_material_expression(material, glow_source)[0] if fade else MEL.get_material_property_input_node(material, P.MP_EMISSIVE_COLOR)
    glow_output = MEL.get_input_node_output_name_for_material_expression(glow_source, glow) if fade else MEL.get_material_property_input_node_output_name(material, P.MP_EMISSIVE_COLOR)
    while glow.get_editor_property('desc') == SKIN_NOTE:    # the eyes, then the wounds
        switch, glow = glow, MEL.get_inputs_for_material_expression(material, glow)[1]
        glow_output = MEL.get_input_node_output_name_for_material_expression(switch, glow)
    # Everything of an earlier run goes, and so do the textures this skin replaces.
    names = (*SKIN_SAMPLES, 'Roughness', 'AmbientOcclusion')
    for node in MEL.get_material_expressions(material):
        replaced = isinstance(node, unreal.MaterialExpressionTextureSampleParameter2D) and str(node.get_editor_property('parameter_name')) in names
        if replaced or node.get_editor_property('desc') == SKIN_NOTE:
            MEL.delete_material_expression(material, node)

    graph = _SkinGraph(material)
    texture = {name: graph.sample(name, asset % 'Body', sampler) for name, (asset, sampler) in SKIN_SAMPLES.items()}
    tile = {name: graph.sample(name, asset, 'LINEAR_COLOR', name + ' Tiles') for name, asset in DETAIL_SAMPLES.items()}
    large = graph.sample('Large Scale', DETAIL_SAMPLES['Detail Scale'], 'LINEAR_COLOR', 'Large Scale Tiles')
    parts, stains, surface = texture['Skin Parts'], texture['Skin Stains'], texture['Skin Surface']
    detail = graph.code(DETAIL_CODE, 3, {
        'Parts': (parts, 'RGB'), 'Membrane': (parts, 'A'), 'Flat': (stains, 'A'), 'Depth': (graph.node(unreal.MaterialExpressionPixelDepth), ''),
        'Scale': (tile['Detail Scale'], 'RGB'), 'Leather': (tile['Detail Leather'], 'RGB'), 'Horn': (tile['Detail Horn'], 'RGB'), 'LargeScale': (large, 'RGB'),
    }, ('Detail Scale Strength', 'Detail Leather Strength', 'Detail Horn Strength', 'Large Scale Strength', 'Detail Fade Start', 'Detail Fade End'))
    color = graph.code(SKIN_COLOR_CODE, 3, {'Color': (texture['BaseColor'], 'RGB'), 'Bone': (surface, 'A'), 'Stains': (stains, 'RGB'), 'Detail': (detail, '')},
                       ('Horn Brightness', 'Color Strength', 'Stain Strength', 'Skin Brightness', 'Skin Dark Curve', 'Detail Color'))
    normal = graph.code(SKIN_NORMAL_CODE, 3, {'Normal': (texture['Normal'], 'RGB'), 'Detail': (detail, '')})
    rough = graph.code(SKIN_ROUGHNESS_CODE, 1, {'Roughness': (surface, 'G'), 'Stains': (stains, 'RGB'), 'Detail': (detail, '')}, ('Stain Strength', 'Detail Roughness'))
    tint = graph.node(unreal.MaterialExpressionVectorParameter, parameter_name='Wing Tint', group='Skin', default_value=unreal.LinearColor(*WING_TINT, 1.0))
    through = graph.code(SKIN_TRANSMISSION_CODE, 3, {'Color': (color, ''), 'WingTint': (tint, ''), 'Membrane': (parts, 'A'), 'Side': (graph.node(unreal.MaterialExpressionTwoSidedSign), '')}, ('Wing Transmission',))
    eye = {'Mask': (graph.code(EYE_MASK_CODE, 2, {'UV': (graph.node(unreal.MaterialExpressionTextureCoordinate), '')}), '')}
    painted = {'Paint': (texture['BaseColor'], 'RGB'), **eye}
    graph.read_wounds((surface, 'A'), (parts, 'R'))
    open_color = graph.wounds(WOUND_COLOR_CODE, 3, (color, ''), ('Wound Rim', 'Wound Flesh', 'Wound Deep', 'Wound Soak Color', 'Wound Severe Tint', 'Wound Depth', 'Wound Grain', 'Wound Soak', 'Wound Lift'))
    glow, glow_output = graph.wounds(WOUND_GLOW_CODE, 3, (glow, glow_output)), ''
    normal = graph.wounds(WOUND_NORMAL_CODE, 3, (normal, ''), ('Wound Relief', 'Wound Lift'))
    rough = graph.wounds(WOUND_ROUGHNESS_CODE, 1, (rough, ''), ('Wound Roughness', 'Wound Soak', 'Wound Soak Roughness'))
    # The camera fade links its own specular to A of this node.
    shine = graph.node(unreal.MaterialExpressionMultiply, const_a=SPECULAR)
    if own:
        _link(own, own_output, shine, 'A')
    skin_specular = graph.code(SKIN_SPECULAR_CODE, 1, {'Scale': (surface, 'B')}, ('Skin Specular',))
    skin_specular = graph.wounds(WOUND_SPECULAR_CODE, 1, (skin_specular, ''))
    _link(graph.eyes(EYE_SPECULAR_CODE, 1, (skin_specular, ''), painted, ('Eye Specular', 'Eye Pupil Specular')), '', shine, 'B')

    eye_tint = graph.node(unreal.MaterialExpressionVectorParameter, parameter_name='Eye Glow Tint', group='Eyes', default_value=unreal.LinearColor(*EYE_GLOW_TINT, 1.0))
    out = {'EyesOut': (graph.node(unreal.MaterialExpressionScalarParameter, parameter_name=EYES_OUT, group='Eyes', default_value=0.0, use_custom_primitive_data=True, primitive_data_index=EYES_OUT_PRIMITIVE_DATA_INDEX), '')}
    seen = graph.eyes(EYE_COLOR_CODE, 3, (open_color, ''), {**painted, **out}, ('Eye Color', 'Eye Color Dead'))
    glow = graph.eyes(EYE_GLOW_CODE, 3, (glow, glow_output), {**painted, **out, 'EyeGlowTint': (eye_tint, '')}, ('Eye Glow',))
    normal = graph.eyes(EYE_NORMAL_CODE, 3, (normal, ''), eye)
    rough = graph.eyes(EYE_ROUGHNESS_CODE, 1, (rough, ''), eye, ('Eye Roughness',))
    if fade:
        _link(seen, '', fade['base'], 'A')
        _link(color, '', fade['inside_texture'], 'A')
        _link(glow, '', fade['own_outside'], 'A')
    else:
        _connect(material, seen, '', P.MP_BASE_COLOR)
        _connect(material, glow, '', P.MP_EMISSIVE_COLOR)
    for node, output, prop in ((normal, '', P.MP_NORMAL), (rough, '', P.MP_ROUGHNESS), (surface, 'R', P.MP_AMBIENT_OCCLUSION), (shine, '', P.MP_SPECULAR), (through, '', P.MP_SUBSURFACE_COLOR)):
        _connect(material, node, output, prop)
    _save(material)


def _dress_instance(part):
    instance = unreal.load_asset('%s/MI_Dragon_%s' % (DRAGON_FOLDER, part))
    # An instance keeps the values of parameters its parent no longer has, and loads their textures.
    MEL.clear_all_material_instance_parameters(instance)
    wanted = {'Emissive': unreal.load_asset(GLOW_TEXTURES[part]), **{name: unreal.load_asset('%s/%s' % (SKIN_TEXTURES, asset % part)) for name, (asset, _) in SKIN_SAMPLES.items()}}
    for name, texture in wanted.items():
        MEL.set_material_instance_texture_parameter_value(instance, name, texture)
    for name in TUNED_IN_INSTANCES[part]:
        MEL.set_material_instance_scalar_parameter_value(instance, name, SKIN_VALUES[name])
    if part == 'Body':
        for switch in (EYE_SWITCH, WOUND_SWITCH):
            MEL.set_material_instance_static_switch_parameter_value(instance, switch, True)
        MEL.set_material_instance_vector_parameter_value(instance, 'Eye Glow Tint', unreal.LinearColor(*EYE_GLOW_TINT, 1.0))
    if part == 'Wing':
        overrides = instance.get_editor_property('base_property_overrides')
        overrides.set_editor_property('override_shading_model', True)
        overrides.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
        instance.set_editor_property('base_property_overrides', overrides)
    MEL.update_material_instance(instance)
    used = {name: MEL.get_material_instance_texture_parameter_value(instance, name) for name in wanted}
    if used != wanted:
        raise RuntimeError('%s reads %s' % (instance.get_name(), used))
    for switch in (EYE_SWITCH, WOUND_SWITCH):
        if MEL.get_material_instance_static_switch_parameter_value(instance, switch) != (part == 'Body'):
            raise RuntimeError('%s has the wrong switch %s' % (instance.get_name(), switch))
    unreal.EditorAssetLibrary.save_loaded_asset(instance, False)
    return {name: texture.get_name() for name, texture in used.items()}


def _build_wound_settings():
    path = '%s/%s' % (DRAGON_FOLDER, WOUND_SETTINGS)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.BFBossWoundSettings)
    settings = unreal.load_asset(path) or unreal.AssetToolsHelpers.get_asset_tools().create_asset(WOUND_SETTINGS, DRAGON_FOLDER, unreal.BFBossWoundSettings, factory)

    # The struct members are EditDefaultsOnly, which Python can only write as text.
    def stage(fraction, wounds):
        made = unreal.BFBossWoundStage()
        made.import_text('(HPFraction=%g,Wounds=%g)' % (fraction, wounds))
        return made
    for key, value in {'stages': [stage(*values) for values in WOUND_STAGES], 'wound_parameter': WOUND_LEVEL, 'eyes_out_parameter': EYES_OUT, **WOUND_TIMES}.items():
        settings.set_editor_property(key, value)
    unreal.EditorAssetLibrary.save_loaded_asset(settings, False)

    def component():
        return unreal.get_default_object(unreal.load_asset(DRAGON_BLUEPRINT).generated_class()).get_component_by_class(unreal.BFBossWoundComponent)
    if component().get_editor_property('settings') != settings:
        component().set_editor_property('settings', settings)
        unreal.BlueprintEditorLibrary.compile_blueprint(unreal.load_asset(DRAGON_BLUEPRINT))
        unreal.EditorAssetLibrary.save_asset(DRAGON_BLUEPRINT, only_if_is_dirty=False)
    if component().get_editor_property('settings') != settings:
        raise RuntimeError('BP_Dragon did not take ' + path)
    return [s.export_text() for s in settings.get_editor_property('stages')]


def build_dragon_skin(textures=True):
    report = {'textures': _import_skin_textures(None if textures is True else textures) if textures else 'kept'}
    material = unreal.load_asset('%s/%s' % (DRAGON_FOLDER, DRAGON_MATERIAL))
    if not material:
        raise RuntimeError('missing %s/%s' % (DRAGON_FOLDER, DRAGON_MATERIAL))
    _build_skin(material)
    report.update({part: _dress_instance(part) for part in SKIN_PARTS})
    report['wounds'] = _build_wound_settings()
    statistics = MEL.get_statistics(material)
    report['instructions'], report['samplers'] = statistics.num_pixel_shader_instructions, statistics.num_samplers
    return report
