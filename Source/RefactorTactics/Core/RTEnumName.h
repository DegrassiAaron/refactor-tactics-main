#pragma once

#include "CoreMinimal.h"
#include "UObject/Class.h"                   // UEnum::GetNameStringByValue
#include "UObject/ReflectedTypeAccessors.h" // StaticEnum: e' qui che vive, non in Class.h

/**
 * IL NOME DI UN VALORE D'ENUM, dichiarato una volta.
 *
 * ## Perche' un header e non una copia per `.cpp`
 *
 * Un `template` in un namespace ANONIMO, ripetuto in due `.cpp`, diventa una ridefinizione appena la unity
 * build mette quei file nella stessa translation unit: i loro namespace anonimi diventano lo stesso namespace
 * (#1548, stessa famiglia di #1530). Una definizione sola, in un header `#pragma once`, la unity build la vede
 * una volta; il namespace nominato la rende la stessa entita' in ogni translation unit che la include.
 *
 * ## Un valore fuori enum si mostra GREZZO
 *
 * Il ripiego sul numero scatta quando il **nome** e' vuoto, non solo quando `StaticEnum` e' **nullo**. Un
 * valore fuori enum — un cast di un intero che nessun enumeratore copre — ha `GetNameStringByValue` vuoto, e
 * restituirlo tale e quale farebbe sparire il campo dal report senza dire che c'era qualcosa.
 *
 * Non e' uno `switch` scritto a mano: sarebbe un secondo elenco degli stessi valori. Stesso criterio di
 * `URTTurnLogLibrary::DescribeOutcome`.
 *
 * ⚠️ **Serve un `UENUM()`.** Senza reflection `StaticEnum<TEnum>()` e' nullo e si ottiene il numero: e'
 * degradazione voluta, non un errore da diagnosticare.
 */
namespace RTReflection
{
	/**
	 * Il nome dell'enumeratore, o il valore grezzo se l'enum non e' riflesso o il valore non e' coperto.
	 *
	 * ⚠️ Il nome torna **senza** il prefisso del tipo (`GetNameStringByValue` da' `Move`, non
	 * `ERTMatchPhase::Move`): chi lo scrive in un report o in un log lo qualifica se serve.
	 *
	 * L'esempio e' `ERTMatchPhase` perche' e' uno dei tipi su cui questa funzione viene chiamata
	 * (`FRTTurnLogEntry::Phase`). ⚠️ Non `ERTResolutionPhase`: quell'enum non ha `Move`, ha `FastMovement`
	 * e `NormalMovement` (ADR-0003 §3).
	 */
	template <typename TEnum>
	FString EnumName(TEnum Value)
	{
		const UEnum* Enum = StaticEnum<TEnum>();
		const FString Name = Enum ? Enum->GetNameStringByValue(static_cast<int64>(Value)) : FString();
		return Name.IsEmpty() ? FString::FromInt(static_cast<int32>(Value)) : Name;
	}
}
