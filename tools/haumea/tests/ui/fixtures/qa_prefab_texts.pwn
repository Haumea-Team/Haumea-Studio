// A sign with material text and a 3D text label, for a prefab of both.
#include <a_samp>

stock QaPrefabTexts()
{
	new o = CreateObject(19353, 2000.000000, -3000.000000, 5.000000, 0.000000, 0.000000, 0.000000);
	SetObjectMaterialText(o, "Hello sign", 0, OBJECT_MATERIAL_SIZE_256x128, "Arial", 24, 1, 0xFFFFFFFF, 0, OBJECT_MATERIAL_TEXT_ALIGN_CENTER);
	Create3DTextLabel("Hello label", 0xFFFFFFFF, 2003.0, -3000.0, 5.0, 20.0, 0, 0);
}
