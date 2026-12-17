// Three objects with different materials, for Copy materials / Paste materials.
#include <a_samp>

stock QaMaterials()
{
	new crate_a = CreateObject(1271, 2000.0, -3000.0, 5.0, 0.0, 0.0, 0.0);
	new crate_b = CreateObject(1271, 2004.0, -3000.0, 5.0, 0.0, 0.0, 0.0);
	new wall_c = CreateObject(19353, 2010.0, -3000.0, 5.0, 0.0, 0.0, 90.0);
	new plain_d = CreateObject(1271, 2014.0, -3000.0, 5.0, 0.0, 0.0, 0.0);
	SetObjectMaterial(crate_a, 0, 19297, "matcolours", "white", 0xFFFF0000);
	SetObjectMaterialText(crate_a, "QaHello", 1, OBJECT_MATERIAL_SIZE_256x128, "Arial", 24, 1, 0xFFFFFFFF, 0, OBJECT_MATERIAL_TEXT_ALIGN_CENTER);
	SetObjectMaterial(crate_b, 0, 19297, "matcolours", "white", 0);
	SetObjectMaterialText(crate_b, "QaOld", 2, OBJECT_MATERIAL_SIZE_256x128, "Arial", 24, 1, 0xFFFFFFFF, 0, OBJECT_MATERIAL_TEXT_ALIGN_CENTER);
	SetObjectMaterial(wall_c, 3, 19297, "matcolours", "white", 0xFF00FF00);
}
