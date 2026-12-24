"""Makes the materials in Content/Look. After changing it: close the editor, delete the files in Content/Look, open the
editor, run: py "<full path to the project>/Scripts/MakeLookMaterials.py", then close and open the editor once more, because
athletes and balls look their paint up while it starts. "git restore Content/Look" brings the old files back.

M_Kit paints athletes and the ball. Every vertex says which colour of the uniform it wears (EPaint in Look/Sculpt.h)
and how rough it is (LookMesh.cpp packs both), so one material and one mesh serve every player.
M_Field is the grass, the lines and the yard numbers, all worked out from the place on the ground.
"""
import unreal

Lib = unreal.MaterialEditingLibrary
Property = unreal.MaterialProperty
Float1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
Float3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3

DIGITS = r"""
struct FPrint
{
	// Distances whose outlines keep sharp corners.
	float Box(float2 P, float2 Low, float2 High)
	{
		float2 D = abs(P - (Low + High) * 0.5) - (High - Low) * 0.5;
		return max(D.x, D.y);
	}
	float Bar(float2 P, float2 A, float2 B, float Half)
	{
		float2 Along = normalize(B - A);
		float2 Q = P - (A + B) * 0.5;
		return max(abs(dot(Q, Along)) - length(B - A) * 0.5, abs(dot(Q, float2(-Along.y, Along.x))) - Half);
	}
	// A block digit 0.64 wide and 1 tall.
	float Digit(int N, float2 P)
	{
		const float W = 0.64;
		const float T = 0.2;
		float D = 1000;
		if (N == 1)
		{
			D = Box(P, float2(0.22, 0), float2(0.43, 1));
			D = min(D, Box(P, float2(0.08, 0), float2(0.57, 0.16)));
			return max(min(D, Bar(P, float2(0.06, 0.74), float2(0.30, 0.94), 0.085)), P.y - 1);
		}
		if (N == 7)
		{
			D = Box(P, float2(0, 1 - T), float2(W, 1));
			return min(D, max(max(max(Bar(P, float2(0.56, 0.95), float2(0.24, -0.1), 0.11), -P.y), P.y - 1), P.x - W));
		}
		if (N == 4)
		{
			D = Box(P, float2(W - T - 0.05, 0), float2(W - 0.05, 1));
			D = min(D, Box(P, float2(0, 0.24), float2(W, 0.42)));
			return min(D, max(max(Bar(P, float2(0.06, 0.24), float2(0.40, 1.1), 0.1), P.y - 1), 0.24 - P.y));
		}
		if (N != 1) D = min(D, Box(P, float2(0, 1 - T), float2(W, 1)));
		if (N != 7) D = min(D, Box(P, float2(0, 0), float2(W, T)));
		if (N != 0) D = min(D, Box(P, float2(0, 0.5 - T * 0.5), float2(W, 0.5 + T * 0.5)));
		if (N != 2 && N != 3) D = min(D, Box(P, float2(0, 0.5), float2(T, 1)));
		if (N != 5 && N != 6) D = min(D, Box(P, float2(W - T, 0.5), float2(W, 1)));
		if (N == 0 || N == 2 || N == 6 || N == 8) D = min(D, Box(P, float2(0, 0), float2(T, 0.5)));
		if (N != 2) D = min(D, Box(P, float2(W - T, 0), float2(W, 0.5)));
		float2 Q = abs(P - float2(W, 1) * 0.5);
		return max(D, (Q.x + Q.y - (W * 0.5 + 0.5 - 0.12)) * 0.7071);
	}
};
"""

KIT = DIGITS + r"""
struct FCloth
{
	float Hash(float3 P)
	{
		P = frac(P * float3(0.1031, 0.1130, 0.1370));
		P += dot(P, P.yzx + 33.33);
		return frac((P.x + P.y) * P.z * 5.17);
	}
	float Noise(float3 P)
	{
		float3 Cell = floor(P);
		float3 In = P - Cell;
		In = In * In * (3 - 2 * In);
		float2 X = float2(0, 1);
		float4 Low = float4(Hash(Cell), Hash(Cell + X.yxx), Hash(Cell + X.xyx), Hash(Cell + X.yyx));
		float4 High = float4(Hash(Cell + X.xxy), Hash(Cell + X.yxy), Hash(Cell + X.xyy), Hash(Cell + X.yyy));
		float4 Mid = lerp(Low, High, In.z);
		return lerp(lerp(Mid.x, Mid.y, In.x), lerp(Mid.z, Mid.w, In.x), In.y);
	}
	// Round-backed folds with creases between them.
	float Fold(float3 P)
	{
		float N = Noise(P + 0.6 * Noise(P * 0.7 + 5)) * 2 - 1;
		return sqrt(N * N + 0.01);
	}
};
FCloth Cloth;

int Which = (int)round(Code.x);
float3 Color = Tint * Tint;
Rough = Code.y;
if (Which == 1) Color *= Jersey;
if (Which == 2) Color *= Trim;
if (Which == 3) Color *= Pants;
if (Which == 4) Color *= Skin;
if (Which == 5) Color *= Helmet;

// The number, printed straight onto the chest and back of the standing player.
float3 Place = float3(Deep.x, Flat.x, Flat.y);
float Blur = max(fwidth(Place.y) + fwidth(Place.z), 0.0001);
float Edge = max(fwidth(Place.x) + fwidth(Place.y), 0.0001);
if (Which == 3 && abs(Place.y) > 0.115)
{
	// Down the outside of the leg: the jersey's colour between two thin lines of trim.
	float Off = abs(Place.x + 0.002);
	Color = lerp(Color, Trim, saturate(0.5 - (Off - 0.021) / Edge));
	Color = lerp(Color, Jersey, saturate(0.5 - (Off - 0.014) / Edge));
}
if (Which == 5)
{
	float Off = abs(Place.y);
	Color = lerp(Color, Jersey * 0.1, saturate(0.5 - (Off - 0.021) / Edge));
	Color = lerp(Color, Trim, saturate(0.5 - (Off - 0.016) / Edge));
}
if (Deep.y > 0.99)
{
	FPrint Print;
	bool bFront = Place.x > 0;
	float Tall = bFront ? 0.200 : 0.225;
	float2 P = float2(bFront ? -Place.y : Place.y, Place.z - (bFront ? 1.383 : 1.385)) / Tall + float2(0, 0.5);
	int N = (int)round(Number);
	float D = N < 10 ? Print.Digit(N, P + float2(0.32, 0)) : min(Print.Digit(N / 10, P + float2(0.70, 0)), Print.Digit(N % 10, P - float2(0.06, 0)));
	Blur /= Tall;
	Color = lerp(Color, Jersey * 0.12, saturate(0.5 - (D - 0.045) / Blur));
	Color = lerp(Color, Trim, saturate(0.5 - D / Blur));
}
Shine = Rough > 0.58 ? 0.25 : 0.5;
Open = Shade;

// Folds and grain are too fine for the mesh, so only the light sees them. High is in metres.
float High = 0;
float Pixel = max(length(ddx(World)), length(ddy(World))) * 0.01;
if ((Which == 1 || Which == 2) && Place.z > 0.6)
{
	// Loose above the belt and on the sleeves, stretched tight over the pads.
	float Slack = 0.25 + 0.75 * max(1 - smoothstep(1.20, 1.42, Place.z), smoothstep(0.20, 0.26, abs(Place.y)) * (1 - smoothstep(1.44, 1.52, Place.z)));
	float Hang = Place.z * 15 + abs(Place.y) * 9;
	High = 0.0075 * Slack * Cloth.Fold(float3(Place.x * 8, Place.y * 7, Hang)) + 0.0020 * Slack * Cloth.Fold(float3(Place.x * 21, Place.y * 19 + 4, Hang * 2.3));
	// The jersey is knitted with tiny holes.
	float3 Side = abs(cross(ddx(Place), ddy(Place)));
	float2 Knit = Side.z > max(Side.x, Side.y) ? Place.xy : Side.x > Side.y ? Place.yz : Place.xz;
	float2 Hole = frac(Knit / 0.0055 + float2(0, 0.5) * floor(Knit.x / 0.0055)) - 0.5;
	Color *= 1 - 0.28 * smoothstep(0.32, 0.18, length(Hole)) * saturate(1.5 - Pixel / 0.0011);
}
else if (Which == 1 || (Which == 0 && Place.z < 0.3 && Rough > 0.85))
{
	// Ribbed socks.
	High = 0.00025 * sin(Place.z * 900) * saturate(1.5 - Pixel / 0.0011) + 0.0012 * Cloth.Fold(float3(Place.xy * 14, Place.z * 34));
}
else if (Which == 3)
{
	float Bend = exp(-pow((Place.z - 0.50) / 0.07, 2)) + exp(-pow((Place.z - 0.93) / 0.07, 2)) * 1.2 + exp(-pow((Place.z - 0.44) / 0.03, 2));
	High = 0.0035 * (0.12 + Bend) * Cloth.Fold(float3(Place.x * 13, abs(Place.y) * 13, Place.z * 30 + Place.x * 14 - abs(Place.y) * 10));
}
else if (Which == 4)
{
	Color *= lerp(0.88, 1.1, Cloth.Noise(Place * 26)) * lerp(float3(1.05, 0.97, 0.95), float3(0.97, 1.01, 1.02), Cloth.Noise(Place * 9 + 3));
}
else if (Which == 6)
{
	// Pebbled leather.
	High = 0.0005 * Cloth.Noise(Place * 420) * saturate(1.6 - Pixel / 0.0011);
	Color *= lerp(0.75, 1.15, Cloth.Noise(Place * 420)) * lerp(0.85, 1.1, Cloth.Noise(Place * 30));
}
else if (Which == 0 && Place.z > 0.7 && Place.z < 1.0 && abs(Place.y) > 0.15)
{
	High = 0.0014 * Cloth.Fold(Place * float3(38, 38, 60)); // gloves
}
float3 Away = normalize(Face);
float3 Right = ddx(World);
float3 Down = ddy(World);
float3 Up1 = cross(Down, Away);
float3 Up2 = cross(Away, Right);
float Size = dot(Right, Up1);
Bump = normalize(abs(Size) * Away - sign(Size) * 100 * (ddx(High) * Up1 + ddy(High) * Up2));
return Color * lerp(0.55, 1, Shade);
"""

# Distances in metres. X runs along the field, and the goal line that one on one plays to is 20 yards ahead of the start.
FIELD = DIGITS + r"""
struct FTurf
{
	float Hash(float2 P)
	{
		P = frac(P * float2(0.1031, 0.1130));
		P += dot(P, P.yx + 33.33);
		return frac((P.x + P.y) * P.y * 7.31);
	}
	float Noise(float2 P)
	{
		float2 Cell = floor(P);
		float2 In = P - Cell;
		In = In * In * (3 - 2 * In);
		return lerp(lerp(Hash(Cell), Hash(Cell + float2(1, 0)), In.x), lerp(Hash(Cell + float2(0, 1)), Hash(Cell + 1), In.x), In.y);
	}
	// Noise that fades to its average before it gets too fine for the pixels.
	float Soft(float2 P, float Size, float Pixel) { return lerp(0.5, Noise(P / Size), saturate(1.5 - 2 * Pixel / Size)); }
};
FTurf Turf;
FPrint Print;
const float Yard = 0.9144;
float2 M = World.xy * 0.01;
float2 Wide = max(fwidth(M), 0.0002);
float Pixel = max(Wide.x, Wide.y);
float Thin = min(Wide.x, Wide.y);

// Blades: every small cell holds a few, each with its own place, turn and shade, and the tallest one shows.
float Near = saturate(1.6 - Thin / 0.0022);
float Fine = 0.5;
float2 Lean = 0;
if (Near > 0)
{
	float Tallest = 0.06;
	float Shown = 0.16;
	for (int Layer = 0; Layer < 3; ++Layer)
	{
		float2 P = M / 0.021 + Layer * 17.31;
		for (int Each = 0; Each < 9; ++Each)
		{
			float2 Cell = floor(P) + float2(Each % 3, Each / 3) - 1;
			float A = Turf.Hash(Cell + 0.5);
			float B = Turf.Hash(Cell + 71.7);
			float C = Turf.Hash(Cell * 1.7 + 13.1);
			float Turn = A * 6.2832;
			float2 Way = float2(cos(Turn), sin(Turn));
			float2 Q = P - Cell - float2(B, C);
			float Along = dot(Q, Way) / 0.95;
			float Off = abs(Q.x * Way.y - Q.y * Way.x + Along * Along * (B - 0.5) * 0.5);
			float Tall = frac(A * 7.7 + B * 3.3) * 0.8 + 0.2;
			if (abs(Along) < 1 && Off < 0.13 * (1 - Along * 0.5 - 0.5 * Along * Along) && Tall > Tallest)
			{
				Tallest = Tall;
				Shown = (0.30 + 0.55 * frac(C * 5.1)) * (0.72 + 0.4 * Along) * (1.1 - Off * 2.4) * (0.45 + 0.75 * Tall);
				Lean = Way * 0.8 + float2(-Way.y, Way.x) * (Off - 0.06) * 4;
			}
		}
	}
	Fine = lerp(0.42, Shown, Near);
	Lean *= Near;
}
else
{
	Fine = 0.42;
}
// Further off the blades blur into tufts, then into patches.
float Mean = sqrt(Pixel * Thin);
float Tuft = Turf.Soft(M + 7, 0.030, Mean) * 0.45 + Turf.Soft(M + 19, 0.075, Mean) * 0.3 + Turf.Soft(M * float2(1, 1.1) + 3, 0.19, Mean) * 0.25;
float Patch = Turf.Soft(M + 31, 1.7, Pixel) * 0.6 + Turf.Soft(M + 57, 6.3, Pixel) * 0.4;
float3 Grass = lerp(float3(0.040, 0.088, 0.018), float3(0.062, 0.118, 0.026), Patch);
Grass = lerp(Grass, float3(0.115, 0.118, 0.045), 0.3 * saturate(Turf.Soft(M + 91, 0.42, Pixel) * 2 - 1.1));
Grass *= Fine / 0.42 * lerp(lerp(0.35, 0.75, Near), lerp(1.65, 1.25, Near), Tuft);

// The mower goes up and down every five yards. Grass leaning away from you looks lighter.
float X = M.x / Yard - 20;
float Y = M.y / Yard;
float Stripe = X / 10;
float Edge = Wide.x / Yard / 10;
float Mown = saturate(0.5 + (0.25 - abs(frac(Stripe) - 0.5)) / Edge) * 2 - 1;
float2 See = Eye.xy / max(length(Eye.xy), 0.01);
Grass *= 1 + Mown * (0.09 - 0.16 * See.x * saturate(1.4 - abs(Eye.z)));

// Paint. X is measured in yards from the goal line, back towards the other one.
float Back = -X;
const float Half = 26.65;
bool bInside = Back > -10.2 && Back < 110.2 && abs(Y) < Half + 2;
float Line = 1000;
if (bInside)
{
	float Five = abs(frac(Back / 5 + 0.5) - 0.5) * 5 - 0.055;
	bool bPlay = Back > -0.2 && Back < 100.2;
	float One = max(abs(frac(Back + 0.5) - 0.5) - 0.055, min(abs(abs(Y) - 3.08), abs(abs(Y) - Half + 0.5)) - 0.33);
	Line = max(bPlay ? min(Five, One) : 1000, abs(Y) - Half);
	Line = min(Line, max(abs(Back) - 0.11, abs(Y) - Half));
	Line = min(Line, max(abs(Back - 100) - 0.11, abs(Y) - Half));
	float2 Rim = abs(float2(Back - 50, Y)) - float2(60, Half);
	Line = min(Line, max(max(Rim.x, Rim.y) - 2, -max(Rim.x, Rim.y)));
	// Numbers two yards tall, to be read from the nearer sideline.
	float Ten = round(Back / 10);
	float2 P = float2((Back - Ten * 10) * (Y < 0 ? 1 : -1), Half - 7 - abs(Y));
	if (Ten >= 1 && Ten <= 9 && P.y > -0.5 && P.y < 2.5)
	{
		P /= 2;
		int N = (int)(5 - abs(Ten - 5));
		Line = min(Line, 2 * min(Print.Digit(N, P + float2(0.74, 0)), Print.Digit(0, P - float2(0.10, 0))));
	}
}
Line = Line * Yard - (Fine - 0.42) * 0.05 * Near + (Tuft - 0.5) * 0.012;
float Cover = saturate(0.5 - Line / max(Pixel, 0.004)) * lerp(0.8, 0.97, Tuft) * lerp(1, saturate(Fine * 5), 0.7 * Near);
Rough = lerp(0.88, 0.8, Cover);
Shine = 0.12;
Bump = normalize(float3(Lean * 0.45, 1));
return lerp(Grass, float3(0.70, 0.71, 0.67) * lerp(0.75, 1.3, Fine), Cover);
"""


def new_material(name, usages=()):
    # The athlete holds on to a material that is already there, and the editor crashes when that is taken apart.
    if unreal.EditorAssetLibrary.does_asset_exist('/Game/Look/' + name):
        raise RuntimeError('LOOK delete Content/Look/' + name + '.uasset first, with the editor closed')
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, '/Game/Look', unreal.Material, unreal.MaterialFactoryNew())
    for usage in usages:
        Lib.set_base_material_usage(material, usage)
    return material


def node(material, kind, x, y, **settings):
    made = Lib.create_material_expression(material, kind, x, y)
    for key, value in settings.items():
        made.set_editor_property(key, value)
    return made


def custom(material, code, inputs, extra, x=0, y=0):
    """A node with code. Inputs maps names to (node, output)."""
    made = node(material, unreal.MaterialExpressionCustom, x, y)
    made.set_editor_property('code', code.strip())
    made.set_editor_property('output_type', Float3)
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', name)
        pins.append(pin)
    made.set_editor_property('inputs', pins)
    outputs = []
    for name in extra:
        output = unreal.CustomOutput()
        output.set_editor_property('output_name', name)
        output.set_editor_property('output_type', Float3 if name == 'Bump' else Float1)
        outputs.append(output)
    made.set_editor_property('additional_outputs', outputs)
    for name, (source, pin) in inputs.items():
        if not Lib.connect_material_expressions(source, pin, made, name):
            unreal.log_error('LOOK could not connect ' + name)
    return made


def make_kit():
    material = new_material('M_Kit', (unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH,))
    material.set_editor_property('tangent_space_normal', False)
    tint = node(material, unreal.MaterialExpressionVertexColor, -700, -300)
    uvs = [node(material, unreal.MaterialExpressionTextureCoordinate, -700, -100 + 100 * i, coordinate_index=i) for i in range(3)]
    inputs = {'Tint': (tint, ''), 'Shade': (tint, 'A'), 'Code': (uvs[0], ''), 'Flat': (uvs[1], ''), 'Deep': (uvs[2], '')}
    for index, name in enumerate(('Jersey', 'Trim', 'Pants', 'Skin', 'Helmet')):
        color = node(material, unreal.MaterialExpressionVectorParameter, -700, 250 + 150 * index, parameter_name=name, default_value=unreal.LinearColor(0.5, 0.5, 0.5, 1))
        inputs[name] = (color, '')
    inputs['Number'] = (node(material, unreal.MaterialExpressionScalarParameter, -700, 1050, parameter_name='Number', default_value=0), '')
    inputs['World'] = (node(material, unreal.MaterialExpressionWorldPosition, -700, 1150), '')
    inputs['Face'] = (node(material, unreal.MaterialExpressionVertexNormalWS, -700, 1300), '')
    paint = custom(material, KIT, inputs, ('Rough', 'Shine', 'Open', 'Bump'))
    Lib.connect_material_property(paint, 'Bump', Property.MP_NORMAL)
    Lib.connect_material_property(paint, '', Property.MP_BASE_COLOR)
    Lib.connect_material_property(paint, 'Rough', Property.MP_ROUGHNESS)
    Lib.connect_material_property(paint, 'Shine', Property.MP_SPECULAR)
    Lib.connect_material_property(paint, 'Open', Property.MP_AMBIENT_OCCLUSION)
    return material


def make_field():
    material = new_material('M_Field')
    material.set_editor_property('tangent_space_normal', False)
    inputs = {'World': (node(material, unreal.MaterialExpressionWorldPosition, -700, 0), ''), 'Eye': (node(material, unreal.MaterialExpressionCameraVectorWS, -700, 150), '')}
    paint = custom(material, FIELD, inputs, ('Rough', 'Shine', 'Bump'))
    Lib.connect_material_property(paint, '', Property.MP_BASE_COLOR)
    Lib.connect_material_property(paint, 'Rough', Property.MP_ROUGHNESS)
    Lib.connect_material_property(paint, 'Shine', Property.MP_SPECULAR)
    Lib.connect_material_property(paint, 'Bump', Property.MP_NORMAL)
    return material


for made in (make_kit(), make_field()):
    Lib.recompile_material(made)
    unreal.EditorAssetLibrary.save_loaded_asset(made, False)
    unreal.log('LOOK saved ' + made.get_path_name() + '. Restart the editor to see it.')
