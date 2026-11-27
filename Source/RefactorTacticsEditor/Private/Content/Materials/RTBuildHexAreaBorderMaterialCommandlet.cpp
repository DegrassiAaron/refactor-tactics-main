#include "Content/Materials/RTBuildHexAreaBorderMaterialCommandlet.h"
#include "Content/Materials/RTHexAreaBorderMaterial.h"

URTBuildHexAreaBorderMaterialCommandlet::URTBuildHexAreaBorderMaterialCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
}

int32 URTBuildHexAreaBorderMaterialCommandlet::Main(const FString& Params)
{
	TArray<FString> Tokens;
	TArray<FString> Switches;
	TMap<FString, FString> Options;
	ParseCommandLine(*Params, Tokens, Switches, Options);

	return RTHexAreaBorderMaterial::Build(Switches.Contains(TEXT("DryRun")));
}
