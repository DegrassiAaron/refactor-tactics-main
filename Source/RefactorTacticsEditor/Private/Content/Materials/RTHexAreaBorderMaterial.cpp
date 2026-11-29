#include "Content/Materials/RTHexAreaBorderMaterial.h"
#include "Content/Materials/RTMaterialRecipe.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "MaterialEditingLibrary.h"
#include "Map/Overlay/RTAreaBorderTypes.h"
#include "Map/RTHexLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionPerInstanceCustomData.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/SoftObjectPath.h"

DEFINE_LOG_CATEGORY_STATIC(LogRTHexAreaBorderMaterial, Log, All);

const TCHAR* const RTHexAreaBorderMaterial::PinUV = TEXT("UV");
const TCHAR* const RTHexAreaBorderMaterial::PinColor = TEXT("Color");
const TCHAR* const RTHexAreaBorderMaterial::PinGlowMask = TEXT("GlowMask");
const TCHAR* const RTHexAreaBorderMaterial::PinThinMask = TEXT("ThinMask");
const TCHAR* const RTHexAreaBorderMaterial::CustomDescription = TEXT("HexAreaBorder");
const TCHAR* const RTHexAreaBorderMaterial::OutputOpacity = TEXT("BorderOpacity");

namespace
{
	/** La cella da cui la ricetta misura: centro, origine e scala neutri. `AxialToWorld` e' affine, quindi basta una. */
	const FRTCellId AreaBorderProbeCell(0, 0, 0);

	/** Dal centro della cella al punto medio del lato `EdgeIndex`, nel piano: la direzione e' quella del ponte fra le numerazioni. */
	FVector2D AreaBorderEdgeOffset(const int32 EdgeIndex)
	{
		// Scala 1: la cella ha circumraggio 1, come la UV della mesh. Il punto medio del lato e' a distanza apotema.
		const FVector Center = URTHexLibrary::AxialToWorld(AreaBorderProbeCell, FVector::ZeroVector, 1.f, 0.f);
		const FVector Mid = URTHexLibrary::EdgeMidpointWorld(AreaBorderProbeCell,
			URTHexLibrary::DirectionForEdgeIndex(EdgeIndex), FVector::ZeroVector, 1.f, 0.f);
		return FVector2D(Mid - Center);
	}

	/** Un numero nel codice HLSL: sempre col punto decimale, cosi' il compilatore lo legge come float. */
	FString AreaBorderHlsl(const double Value)
	{
		return FString::Printf(TEXT("%.6f"), Value);
	}

	bool SaveAreaBorderMaterialPackage(UObject* Asset)
	{
		UPackage* Package = Asset ? Asset->GetOutermost() : nullptr;
		if (!Package)
		{
			return false;
		}
		const FString FileName = FPackageName::LongPackageNameToFilename(
			Package->GetName(), FPackageName::GetAssetPackageExtension());

		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		Args.SaveFlags = SAVE_NoError;
		return UPackage::SavePackage(Package, Asset, *FileName, Args);
	}

	/** Un dato per istanza scalare, neutro a zero: un'istanza appena nata non ha nessun lato acceso. */
	UMaterialExpressionPerInstanceCustomData* AddAreaBorderChannel(UMaterial* Material, const int32 Index, const int32 Y)
	{
		UMaterialExpressionPerInstanceCustomData* Node = Cast<UMaterialExpressionPerInstanceCustomData>(
			UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionPerInstanceCustomData::StaticClass(), -900, Y));
		if (Node)
		{
			Node->DataIndex = static_cast<uint32>(Index);
			Node->ConstDefaultValue = 0.f;
		}
		return Node;
	}

	/** Crea (o riusa) un asset, ne ricostruisce il grafo e lo salva. Zero = riuscito. */
	int32 BuildAreaBorderAsset(const TCHAR* ObjectPath, const bool bFront)
	{
		const FSoftObjectPath Path(ObjectPath);
		const FString PackageName = Path.GetLongPackageName();
		const FString AssetName = Path.GetAssetName();

		UMaterial* Material = LoadObject<UMaterial>(nullptr, ObjectPath, nullptr, LOAD_NoWarn);
		bool bCreated = false;
		if (!Material)
		{
			UPackage* Package = CreatePackage(*PackageName);
			if (!Package)
			{
				return 1;
			}
			Package->FullyLoad();
			Material = NewObject<UMaterial>(Package, FName(*AssetName), RF_Public | RF_Standalone);
			bCreated = true;
		}

		if (!RTHexAreaBorderMaterial::BuildGraph(Material, bFront))
		{
			UE_LOG(LogRTHexAreaBorderMaterial, Error, TEXT("%s: il grafo non e' stato costruito."), *AssetName);
			return 1;
		}
		if (bCreated)
		{
			FAssetRegistryModule::AssetCreated(Material);
		}
		if (!SaveAreaBorderMaterialPackage(Material))
		{
			UE_LOG(LogRTHexAreaBorderMaterial, Error, TEXT("%s non e' stato salvato."), *AssetName);
			return 1;
		}
		UE_LOG(LogRTHexAreaBorderMaterial, Display, TEXT("%s salvato (%s)."), *AssetName, bCreated ? TEXT("nuovo") : TEXT("ricostruito"));
		return 0;
	}
}

TArray<FVector2D> RTHexAreaBorderMaterial::EdgeNormals()
{
	TArray<FVector2D> Normals;
	Normals.Reserve(6);
	for (int32 Edge = 0; Edge < 6; ++Edge)
	{
		Normals.Add(AreaBorderEdgeOffset(Edge).GetSafeNormal());
	}
	return Normals;
}

double RTHexAreaBorderMaterial::Apothem()
{
	return AreaBorderEdgeOffset(0).Size();
}

FString RTHexAreaBorderMaterial::CustomCode()
{
	const TArray<FVector2D> Normals = EdgeNormals();
	const int32 Dashed = RTAreaBorder::DashedFlag;

	FString Code;
	Code += TEXT("// Generato da RTHexAreaBorderMaterial::CustomCode (#4192). Non modificare nell'asset: cambia la ricetta e rilancia il commandlet.\n");
	Code += TEXT("// Le normali dei sei lati, all'indice di LATO (EdgeIndexForDirection): le scrive la ricetta da URTHexLibrary.\n");
	Code += TEXT("float2 Normals[6];\n");
	for (int32 Edge = 0; Edge < Normals.Num(); ++Edge)
	{
		Code += FString::Printf(TEXT("Normals[%d] = float2(%s, %s);\n"), Edge, *AreaBorderHlsl(Normals[Edge].X), *AreaBorderHlsl(Normals[Edge].Y));
	}
	Code += FString::Printf(TEXT("float Apothem = %s;\n"), *AreaBorderHlsl(Apothem()));
	Code += TEXT("// Le maschere arrivano come float: si arrotondano, poi se ne leggono i bit. Il canale dei lati luminosi porta\n");
	Code += FString::Printf(TEXT("// %d in piu' quando sono tratteggiati.\n"), Dashed);
	Code += TEXT("uint Glow = (uint)round(max(GlowMask, 0.0));\n");
	Code += TEXT("uint Thin = (uint)round(max(ThinMask, 0.0));\n");
	Code += FString::Printf(TEXT("bool bDashed = Glow >= %du;\n"), Dashed);
	Code += FString::Printf(TEXT("Glow = Glow & %du;\n"), Dashed - 1);
	Code += FString::Printf(TEXT("Thin = Thin & %du;\n"), Dashed - 1);
	Code += TEXT("// Un pixel in unita' della UV: le righe sfumano su un pixel invece di seghettare.\n");
	Code += TEXT("float Px = max(max(fwidth(UV.x), fwidth(UV.y)), 0.00001);\n");
	Code += TEXT("float Alpha = 0.0;\n");
	Code += TEXT("for (int i = 0; i < 6; ++i)\n");
	Code += TEXT("{\n");
	Code += TEXT("	// La distanza dal lato i, verso l'interno: zero sul lato, l'apotema al centro.\n");
	Code += TEXT("	float d = Apothem - dot(UV, Normals[i]);\n");
	Code += TEXT("	if (((Glow >> (uint)i) & 1u) != 0u)\n");
	Code += TEXT("	{\n");
	Code += FString::Printf(TEXT("		float Line = saturate((%s - d) / Px + 0.5);\n"), *AreaBorderHlsl(GlowLineWidth));
	Code += TEXT("		if (bDashed)\n");
	Code += TEXT("		{\n");
	Code += TEXT("			// La posizione lungo il lato, da 0 (angolo i) a 1 (angolo i+1): il mezzo lato e' la distanza fra il punto\n");
	Code += TEXT("			// medio e un angolo, che a circumraggio 1 sta a distanza 1 dal centro.\n");
	Code += FString::Printf(TEXT("			float t = saturate(dot(UV, float2(-Normals[i].y, Normals[i].x)) / %s + 0.5);\n"),
		*AreaBorderHlsl(2.0 * FMath::Sqrt(1.0 - FMath::Square(Apothem()))));
	Code += FString::Printf(TEXT("			float Segment = min(floor(t * %d.0), %d.0);\n"), DashSegments, DashSegments - 1);
	Code += TEXT("			Line *= (fmod(Segment, 2.0) < 0.5) ? 1.0 : 0.0;\n");
	Code += TEXT("		}\n");
	Code += FString::Printf(TEXT("		float Fade = saturate((%s - d) / %s);\n"),
		*AreaBorderHlsl(GlowFadeWidth), *AreaBorderHlsl(GlowFadeWidth - GlowLineWidth));
	Code += FString::Printf(TEXT("		float Halo = %s * pow(max(Fade, 0.0001), %s);\n"),
		*AreaBorderHlsl(GlowPeakOpacity), *AreaBorderHlsl(GlowFadeExponent));
	Code += TEXT("		Alpha = max(Alpha, max(Line, Halo));\n");
	Code += TEXT("	}\n");
	Code += TEXT("	if (((Thin >> (uint)i) & 1u) != 0u)\n");
	Code += TEXT("	{\n");
	Code += FString::Printf(TEXT("		Alpha = max(Alpha, saturate((%s - d) / Px + 0.5));\n"), *AreaBorderHlsl(ThinLineWidth));
	Code += TEXT("	}\n");
	Code += TEXT("}\n");
	Code += FString::Printf(TEXT("%s = saturate(Alpha);\n"), OutputOpacity);
	Code += TEXT("return Color;");
	return Code;
}

bool RTHexAreaBorderMaterial::BuildGraph(UMaterial* Material, const bool bFront)
{
	return BuildGraph(Material, bFront, CustomCode());
}

bool RTHexAreaBorderMaterial::BuildGraph(UMaterial* Material, const bool bFront, const FString& NodeCode)
{
	if (!Material)
	{
		return false;
	}

	// Il grafo si RICOSTRUISCE a ogni esecuzione (`D-229`): un nodo autorato a mano qui andrebbe perso, ed e' voluto.
	// ⚠️ Con `ClearGraph` e non con `DeleteAllMaterialExpressions` del motore, che ne lascia indietro la meta'.
	RTMaterialRecipe::ClearGraph(Material);

	Material->MaterialDomain = MD_Surface;
	// Traslucido perche' il bagliore sfuma sul terreno; Unlit perche' il colore del bordo e' il colore della palette, non
	// quello che la luce della scena ne farebbe.
	Material->BlendMode = BLEND_Translucent;
	Material->SetShadingModel(MSM_Unlit);
	// L'unica differenza fra i due materiali: quello "davanti" si disegna anche dove un'unita' sta fra la camera e la cella.
	Material->bDisableDepthTest = bFront;
	// ⛔ Senza questo flag, su una mesh istanziata il pacchetto disegnerebbe il materiale di default: in Editor lo
	// accenderebbe il motore da solo al primo uso, e il difetto si vedrebbe soltanto nel pacchetto.
	bool bNeedsRecompile = false;
	UMaterialEditingLibrary::SetMaterialUsage(Material, MATUSAGE_InstancedStaticMeshes, bNeedsRecompile);

	UMaterialExpressionTextureCoordinate* UV = Cast<UMaterialExpressionTextureCoordinate>(
		UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionTextureCoordinate::StaticClass(), -900, -200));
	UMaterialExpressionPerInstanceCustomData3Vector* Color = Cast<UMaterialExpressionPerInstanceCustomData3Vector>(
		UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionPerInstanceCustomData3Vector::StaticClass(), -900, 0));
	UMaterialExpressionPerInstanceCustomData* GlowMask = AddAreaBorderChannel(Material, RTAreaBorder::GlowMaskChannel, 200);
	UMaterialExpressionPerInstanceCustomData* ThinMask = AddAreaBorderChannel(Material, RTAreaBorder::ThinMaskChannel, 400);
	UMaterialExpressionCustom* Custom = Cast<UMaterialExpressionCustom>(
		UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionCustom::StaticClass(), -400, 0));

	if (!UV || !Color || !GlowMask || !ThinMask || !Custom)
	{
		UE_LOG(LogRTHexAreaBorderMaterial, Error, TEXT("le espressioni del materiale non sono nate."));
		return false;
	}

	// La UV0 e' la posizione locale divisa per il raggio (`RTAreaBorderMesh`): nessuna ripetizione.
	UV->CoordinateIndex = 0;
	UV->UTiling = 1.f;
	UV->VTiling = 1.f;

	Color->DataIndex = static_cast<uint32>(RTAreaBorder::ColorChannel);
	Color->ConstDefaultValue = FLinearColor::Black;

	Custom->Description = CustomDescription;
	Custom->OutputType = CMOT_Float3;
	Custom->Code = NodeCode;
	struct FPin { const TCHAR* Name; UMaterialExpression* From; };
	const FPin Pins[] = {
		{ PinUV, UV },
		{ PinColor, Color },
		{ PinGlowMask, GlowMask },
		{ PinThinMask, ThinMask },
	};
	Custom->Inputs.Reset();
	for (const FPin& Pin : Pins)
	{
		FCustomInput Input;
		Input.InputName = FName(Pin.Name);
		Input.Input.Connect(0, Pin.From);
		Custom->Inputs.Add(Input);
	}
	// L'uscita in piu': l'opacita'. Le uscite del nodo si ricostruiscono a mano, perche' qui non passa `PostEditChangeProperty`.
	Custom->AdditionalOutputs.Reset();
	FCustomOutput Opacita;
	Opacita.OutputName = FName(OutputOpacity);
	Opacita.OutputType = CMOT_Float1;
	Custom->AdditionalOutputs.Add(Opacita);
	Custom->RebuildOutputs();

	UMaterialEditingLibrary::ConnectMaterialProperty(Custom, TEXT(""), MP_EmissiveColor);
	if (!UMaterialEditingLibrary::ConnectMaterialProperty(Custom, OutputOpacity, MP_Opacity))
	{
		UE_LOG(LogRTHexAreaBorderMaterial, Error, TEXT("l'uscita %s del nodo Custom non si collega all'opacita'."), OutputOpacity);
		return false;
	}

	// 🔴 `ConnectMaterialProperty` collega e NON spegne la costante in linea del pin: con `UseConstant` acceso il
	// traduttore compila la costante e il nodo collegato non viene letto, senza errori (`M_HexCell`, #3704).
	if (UMaterialEditorOnlyData* Dati = Material->GetEditorOnlyData())
	{
		Dati->EmissiveColor.UseConstant = false;
		Dati->Opacity.UseConstant = false;
	}

	UMaterialEditingLibrary::LayoutMaterialExpressions(Material);
	// `PostEditChange` ricompila. ⛔ NON `RecompileMaterial`: senza un renderer va in crash (vedi `RTUnitOutlineMaterial`).
	Material->PostEditChange();
	Material->MarkPackageDirty();
	return true;
}

int32 RTHexAreaBorderMaterial::Build(const bool bDryRun)
{
	UE_LOG(LogRTHexAreaBorderMaterial, Display, TEXT("%s (col test di profondita'), %s (senza)%s"),
		RTAreaBorder::MaterialPath, RTAreaBorder::FrontMaterialPath, bDryRun ? TEXT("  [DryRun]") : TEXT(""));
	UE_LOG(LogRTHexAreaBorderMaterial, Display,
		TEXT("riga luminosa %.3f, bagliore fino a %.3f (opacita' %.2f, esponente %.1f), riga sottile %.3f, tratti per lato %d; dati per istanza: %d"),
		GlowLineWidth, GlowFadeWidth, GlowPeakOpacity, GlowFadeExponent, ThinLineWidth, DashSegments, RTAreaBorder::NumCustomDataFloats);

	if (bDryRun)
	{
		UE_LOG(LogRTHexAreaBorderMaterial, Display, TEXT("codice del nodo Custom:\n%s"), *CustomCode());
		return 0;
	}

	if (BuildAreaBorderAsset(RTAreaBorder::MaterialPath, /*bFront=*/ false) != 0)
	{
		return 1;
	}
	return BuildAreaBorderAsset(RTAreaBorder::FrontMaterialPath, /*bFront=*/ true);
}
