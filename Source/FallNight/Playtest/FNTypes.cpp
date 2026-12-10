#include "FNTypes.h"

namespace FNWeapons
{
	static FFNWeaponDef Make(FName Id, const TCHAR* Name, EFNAmmoType Ammo, float Damage, float Rate, bool bAuto, int32 Mag,
		float Reload, float Range, float Spread, int32 Pellets, float Recoil, const TCHAR* MeshPath)
	{
		FFNWeaponDef D;
		D.Id = Id;
		D.DisplayName = FText::FromString(Name);
		D.AmmoType = Ammo;
		D.Damage = Damage;
		D.ShotsPerSecond = Rate;
		D.bAutomatic = bAuto;
		D.MagSize = Mag;
		D.ReloadSeconds = Reload;
		D.RangeCm = Range;
		D.SpreadDegrees = Spread;
		D.Pellets = Pellets;
		D.RecoilPitch = Recoil;
		D.Mesh = FSoftObjectPath(MeshPath);
		return D;
	}

	const TArray<FFNWeaponDef>& All()
	{
		// Grounded numbers: 100 health + 100 shield, rifles kill in 5-7 body shots.
		static const TArray<FFNWeaponDef> Weapons = {
			Make("Pistol", TEXT("Pistol"), EFNAmmoType::Light, 22.f, 4.f, false, 12, 1.4f, 9000.f, 1.4f, 1, 0.6f,
				TEXT("/Game/Pakker/Polygon_BattleRoyale_Ekstra/Meshes/Weapons/SK_Wep_Pistol_Heavy_01.SK_Wep_Pistol_Heavy_01")),
			Make("SMG", TEXT("SMG"), EFNAmmoType::Light, 16.f, 11.f, true, 30, 2.0f, 9000.f, 2.4f, 1, 0.3f,
				TEXT("/Game/Pakker/Polygon_BattleRoyale_Ekstra/Meshes/Weapons/SK_Wep_SubMGun_01.SK_Wep_SubMGun_01")),
			Make("Rifle", TEXT("Assault Rifle"), EFNAmmoType::Heavy, 30.f, 6.5f, true, 30, 2.4f, 30000.f, 1.1f, 1, 0.45f,
				TEXT("/Game/Pakker/Polygon_BattleRoyale_Ekstra/Meshes/Weapons/SK_Wep_Rifle_Assault_01.SK_Wep_Rifle_Assault_01")),
			Make("Shotgun", TEXT("Pump Shotgun"), EFNAmmoType::Shells, 11.f, 1.1f, false, 5, 4.0f, 3500.f, 6.f, 9, 2.2f,
				TEXT("/Game/Pakker/Polygon_BattleRoyale_Ekstra/Meshes/Weapons/SK_Wep_Shotgun_01.SK_Wep_Shotgun_01")),
			Make("Sniper", TEXT("Bolt Rifle"), EFNAmmoType::Heavy, 95.f, 0.8f, false, 5, 3.0f, 60000.f, 0.15f, 1, 3.0f,
				TEXT("/Game/Pakker/Polygon_BattleRoyale_Ekstra/Meshes/Weapons/SK_Wep_Sniper_01.SK_Wep_Sniper_01")),
		};
		return Weapons;
	}

	const FFNWeaponDef* Find(FName Id)
	{
		for (const FFNWeaponDef& D : All())
		{
			if (D.Id == Id)
			{
				return &D;
			}
		}
		return nullptr;
	}
}
