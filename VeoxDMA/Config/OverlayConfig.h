#pragma once
#include "../Input/Hotkey.h"
#include "pch.h"
#include <cmath>

// Last on-screen position (and size, when the window is resizable) of one of
// the floating windows. Coordinates are in overlay/monitor space, which is the
// space ImGui uses for windows on the pinned display.
struct WindowPlacement
{
	bool Saved = false;
	float X = 0.f;
	float Y = 0.f;
	float Width = 0.f;
	float Height = 0.f;

	json ToJson() const
	{
		json j;
		j[LIT("Saved")] = Saved;
		j[LIT("X")] = X;
		j[LIT("Y")] = Y;
		j[LIT("Width")] = Width;
		j[LIT("Height")] = Height;
		return j;
	}

	void FromJson(const json& j)
	{
		if (!j.is_object())
			return;
		if (j.contains(LIT("Saved"))) Saved = j[LIT("Saved")];
		if (j.contains(LIT("X"))) X = j[LIT("X")];
		if (j.contains(LIT("Y"))) Y = j[LIT("Y")];
		if (j.contains(LIT("Width"))) Width = j[LIT("Width")];
		if (j.contains(LIT("Height"))) Height = j[LIT("Height")];
	}
};

struct CrosshairConfig
{
	enum Style { Cross, TShape, Dot, Circle };

	static constexpr int MinSize = 2;
	static constexpr int MaxSize = 30;
	static constexpr int MinThickness = 1;
	static constexpr int MaxThickness = 8;
	static constexpr int MaxGap = 20;
	static constexpr int MinDotSize = 2;
	static constexpr int MaxDotSize = 12;

	bool Enabled = false;
	int Shape = Cross;
	int Size = 8;
	int Thickness = 2;
	int Gap = 4;
	bool CenterDot = false;
	int CenterDotSize = 3;
	bool Outline = true;
	D2D1::ColorF Colour{ 1.f, 1.f, 1.f, 1.f };

	json ToJson() const
	{
		return {
			{ LIT("Enabled"), Enabled },
			{ LIT("Shape"), Shape },
			{ LIT("Size"), Size },
			{ LIT("Thickness"), Thickness },
			{ LIT("Gap"), Gap },
			{ LIT("CenterDot"), CenterDot },
			{ LIT("CenterDotSize"), CenterDotSize },
			{ LIT("Outline"), Outline },
			{ LIT("Colour"), {
				{ LIT("r"), Colour.r }, { LIT("g"), Colour.g },
				{ LIT("b"), Colour.b }, { LIT("a"), Colour.a }
			} }
		};
	}

	void FromJson(const json& settings)
	{
		*this = {};
		if (!settings.is_object())
			return;

		auto readBool = [](const json& object, const char* key, bool fallback) {
			const auto item = object.find(key);
			return item != object.end() && item->is_boolean() ? item->get<bool>() : fallback;
		};
		auto readNumber = [](const json& object, const char* key, double fallback, double minimum, double maximum) {
			const auto item = object.find(key);
			if (item == object.end() || !item->is_number())
				return fallback;
			const double value = item->get<double>();
			return std::isfinite(value) ? std::clamp(value, minimum, maximum) : fallback;
		};

		Enabled = readBool(settings, LIT("Enabled"), Enabled);
		const auto shape = settings.find(LIT("Shape"));
		if (shape != settings.end() && shape->is_number_integer()) {
			const auto value = shape->get<std::uint64_t>();
			if (value <= Circle)
				Shape = static_cast<int>(value);
		}
		Size = static_cast<int>(readNumber(settings, LIT("Size"), Size, MinSize, MaxSize));
		Thickness = static_cast<int>(readNumber(settings, LIT("Thickness"), Thickness, MinThickness, MaxThickness));
		Gap = static_cast<int>(readNumber(settings, LIT("Gap"), Gap, 0, MaxGap));
		CenterDot = readBool(settings, LIT("CenterDot"), CenterDot);
		CenterDotSize = static_cast<int>(readNumber(settings, LIT("CenterDotSize"), CenterDotSize, MinDotSize, MaxDotSize));
		Outline = readBool(settings, LIT("Outline"), Outline);
		const auto colour = settings.find(LIT("Colour"));
		if (colour != settings.end() && colour->is_object()) {
			Colour.r = static_cast<float>(readNumber(*colour, LIT("r"), Colour.r, 0, 1));
			Colour.g = static_cast<float>(readNumber(*colour, LIT("g"), Colour.g, 0, 1));
			Colour.b = static_cast<float>(readNumber(*colour, LIT("b"), Colour.b, 0, 1));
			Colour.a = static_cast<float>(readNumber(*colour, LIT("a"), Colour.a, 0, 1));
		}
	}
};

// Window/render settings for the external overlay. Mirrors PureDMADBD's
// OverlayConfig so the same monitor/transparency/frame-cap behaviour ports
// across without dragging the DBD-specific fields along.
class OverlayConfig
{
	std::string ConfigName;

public:
	OverlayConfig(const std::string& name)
	{
		ConfigName = name;
	}

	int MonitorIndex = 0;            // display the overlay is pinned to
	bool FPSEnabled = false;         // small FPS readout in the top-left
	bool StatusPanel = true;         // feature status dots in the top-left
	CrosshairConfig Crosshair;
	int FrameCap = 240;              // default 240 fps, 0 = uncapped
	std::string FontName = "Maven Pro";
	bool Transparent = true;         // per-pixel alpha over the game
	bool HighContrastMenu = false;   // solid menu fills for bright scenes
	bool ClickThroughWhenClosed = true;
	bool AlwaysOnTop = true;
	bool BackdropVisible = false;
	bool BackdropFullscreen = true;
	bool BackdropCustomRes = false;
	int BackdropWidth = 1920;
	int BackdropHeight = 1080;
	// Battle Mode suppresses selected overlays unless an exception is enabled.
	bool BattleMode = false;
	int BattleModeBinding = VK_RBUTTON;
	int BattleModeBehavior = 0;      // 0 = Hold, 1 = Toggle
	bool BattleModeKeepWorldEsp = false;
	bool BattleModeKeepHouseInfo = false;
	bool BattleModeKeepMinimap = false;
	bool BattleModeKeepFullMap = false;
	bool BattleModeKeepMoneyHud = false;
	bool BattleModeKeepVehicles = false;
	bool BattleModeKeepDroppedBags = false;
	bool BattleModeKeepGoldKeyDoors = false;
	bool BattleModeKeepPurpleKeyDoors = false;
	int MenuBinding = VK_INSERT;
	int TransparencyBinding = VK_F10;
	int ExitBinding = VK_END;
	bool PanicMode = false;          // true = immediately blank overlay & stop targeting
	int PanicBinding = Hotkey::Off;
	int ReattachBinding = Hotkey::Off;
	bool MemWriteMaster = false;     // master gate: must be true for any DMA memory write feature to run
	bool CustomCameraDistance = false; // extended third-person camera
	float CameraDistance = 3.5f;     // follow distance in meters (1.0 - 15.0)
	bool FovChanger = false;         // override Cinemachine virtual camera FOV
	float CameraFov = 90.0f;         // target FOV in degrees (20.0 - 160.0)
	D2D1::ColorF BackgroundColour = Colour(0, 0, 0);
	D2D1::ColorF AccentColour = Colour(139, 92, 246);

	// Saved screen placements. The menu and radar also remember their size.
	WindowPlacement MenuWindow;
	WindowPlacement RadarWindow;
	WindowPlacement AlertWindow;
	WindowPlacement StatusPanelWindow;
	WindowPlacement FullMapRoleCounterWindow;
	WindowPlacement MinimapRoleCounterWindow;

	void ToJsonColour(json* j, const std::string& name, D2D1::ColorF* colour)
	{
		(*j)[ConfigName][name][LIT("r")] = colour->r;
		(*j)[ConfigName][name][LIT("g")] = colour->g;
		(*j)[ConfigName][name][LIT("b")] = colour->b;
		(*j)[ConfigName][name][LIT("a")] = colour->a;
	}
	void FromJsonColour(json j, const std::string& name, D2D1::ColorF* colour)
	{
		if (j[ConfigName].contains(name))
		{
			colour->r = j[ConfigName][name][LIT("r")];
			colour->g = j[ConfigName][name][LIT("g")];
			colour->b = j[ConfigName][name][LIT("b")];
			colour->a = j[ConfigName][name][LIT("a")];
		}
	}

	json ToJson()
	{
		json j;
		j[ConfigName][LIT("MonitorIndex")] = MonitorIndex;
		j[ConfigName][LIT("FPSEnabled")] = FPSEnabled;
		j[ConfigName][LIT("StatusPanel")] = StatusPanel;
		j[ConfigName][LIT("Crosshair")] = Crosshair.ToJson();
		j[ConfigName][LIT("FrameCap")] = FrameCap;
		j[ConfigName][LIT("Transparent")] = Transparent;
		j[ConfigName][LIT("HighContrastMenu")] = HighContrastMenu;
		j[ConfigName][LIT("ClickThroughWhenClosed")] = ClickThroughWhenClosed;
		j[ConfigName][LIT("AlwaysOnTop")] = AlwaysOnTop;
		j[ConfigName][LIT("BackdropVisible")] = BackdropVisible;
		j[ConfigName][LIT("BackdropFullscreen")] = BackdropFullscreen;
		j[ConfigName][LIT("BackdropCustomRes")] = BackdropCustomRes;
		j[ConfigName][LIT("BackdropWidth")] = BackdropWidth;
		j[ConfigName][LIT("BackdropHeight")] = BackdropHeight;
		j[ConfigName][LIT("BattleMode")] = BattleMode;
		j[ConfigName][LIT("BattleModeBinding")] = BattleModeBinding;
		j[ConfigName][LIT("BattleModeBehavior")] = BattleModeBehavior;
		j[ConfigName][LIT("BattleModeKeepWorldEsp")] = BattleModeKeepWorldEsp;
		j[ConfigName][LIT("BattleModeKeepHouseInfo")] = BattleModeKeepHouseInfo;
		j[ConfigName][LIT("BattleModeKeepMinimap")] = BattleModeKeepMinimap;
		j[ConfigName][LIT("BattleModeKeepFullMap")] = BattleModeKeepFullMap;
		j[ConfigName][LIT("BattleModeKeepMoneyHud")] = BattleModeKeepMoneyHud;
		j[ConfigName][LIT("BattleModeKeepVehicles")] = BattleModeKeepVehicles;
		j[ConfigName][LIT("BattleModeKeepDroppedBags")] = BattleModeKeepDroppedBags;
		j[ConfigName][LIT("BattleModeKeepGoldKeyDoors")] = BattleModeKeepGoldKeyDoors;
		j[ConfigName][LIT("BattleModeKeepPurpleKeyDoors")] = BattleModeKeepPurpleKeyDoors;
		j[ConfigName][LIT("MenuBinding")] = MenuBinding;
		j[ConfigName][LIT("TransparencyBinding")] = TransparencyBinding;
		j[ConfigName][LIT("ExitBinding")] = ExitBinding;
		j[ConfigName][LIT("PanicMode")] = PanicMode;
		j[ConfigName][LIT("PanicBinding")] = PanicBinding;
		j[ConfigName][LIT("ReattachBinding")] = ReattachBinding;
		j[ConfigName][LIT("MemWriteMaster")] = MemWriteMaster;
		j[ConfigName][LIT("CustomCameraDistance")] = CustomCameraDistance;
		j[ConfigName][LIT("CameraDistance")] = CameraDistance;
		j[ConfigName][LIT("FovChanger")] = FovChanger;
		j[ConfigName][LIT("CameraFov")] = CameraFov;
		j[ConfigName][LIT("FontName")] = FontName;
		j[ConfigName][LIT("MenuWindow")] = MenuWindow.ToJson();
		j[ConfigName][LIT("RadarWindow")] = RadarWindow.ToJson();
		j[ConfigName][LIT("AlertWindow")] = AlertWindow.ToJson();
		j[ConfigName][LIT("StatusPanelWindow")] = StatusPanelWindow.ToJson();
		j[ConfigName][LIT("FullMapRoleCounterWindow")] = FullMapRoleCounterWindow.ToJson();
		j[ConfigName][LIT("MinimapRoleCounterWindow")] = MinimapRoleCounterWindow.ToJson();
		ToJsonColour(&j, LIT("BackgroundColour"), &BackgroundColour);
		ToJsonColour(&j, LIT("AccentColour"), &AccentColour);
		return j;
	}
	void FromJson(const json& j)
	{
		const auto settings = j.find(ConfigName);
		const json defaults = json::object();
		const auto& s = settings == j.end() ? defaults : *settings;
		const auto crosshair = s.find(LIT("Crosshair"));
		Crosshair.FromJson(crosshair == s.end() ? defaults : *crosshair);
		BattleModeKeepWorldEsp = s.value(LIT("BattleModeKeepWorldEsp"), false);
		BattleModeKeepHouseInfo = s.value(LIT("BattleModeKeepHouseInfo"), false);
		BattleModeKeepMinimap = s.value(LIT("BattleModeKeepMinimap"), false);
		BattleModeKeepFullMap = s.value(LIT("BattleModeKeepFullMap"), false);
		BattleModeKeepMoneyHud = s.value(LIT("BattleModeKeepMoneyHud"), false);
		BattleModeKeepVehicles = s.value(LIT("BattleModeKeepVehicles"), false);
		BattleModeKeepDroppedBags = s.value(LIT("BattleModeKeepDroppedBags"), false);
		BattleModeKeepGoldKeyDoors = s.value(LIT("BattleModeKeepGoldKeyDoors"), false);
		BattleModeKeepPurpleKeyDoors = s.value(LIT("BattleModeKeepPurpleKeyDoors"), false);
		if (settings == j.end())
			return;
		MonitorIndex = s.value(LIT("MonitorIndex"), MonitorIndex);
		FPSEnabled = s.value(LIT("FPSEnabled"), FPSEnabled);
		StatusPanel = s.value(LIT("StatusPanel"), StatusPanel);
		FrameCap = s.value(LIT("FrameCap"), FrameCap);
		Transparent = s.value(LIT("Transparent"), Transparent);
		HighContrastMenu = s.value(LIT("HighContrastMenu"), HighContrastMenu);
		ClickThroughWhenClosed = s.value(LIT("ClickThroughWhenClosed"), ClickThroughWhenClosed);
		AlwaysOnTop = s.value(LIT("AlwaysOnTop"), AlwaysOnTop);
		BackdropVisible = s.value(LIT("BackdropVisible"), BackdropVisible);
		BackdropFullscreen = s.value(LIT("BackdropFullscreen"), BackdropFullscreen);
		BackdropCustomRes = s.value(LIT("BackdropCustomRes"), BackdropCustomRes);
		BackdropWidth = s.value(LIT("BackdropWidth"), BackdropWidth);
		BackdropHeight = s.value(LIT("BackdropHeight"), BackdropHeight);
		BattleMode = s.value(LIT("BattleMode"), BattleMode);
		BattleModeBinding = Hotkey::Read(s, LIT("BattleModeBinding"), LIT("BattleModeKey"), Hotkey::LegacyAim, VK_RBUTTON, Hotkey::AimInputs | Hotkey::AllowOff);
		BattleModeBehavior = s.value(LIT("BattleModeBehavior"), BattleModeBehavior);
		MenuBinding = Hotkey::Read(s, LIT("MenuBinding"), LIT("MenuKey"), Hotkey::LegacyMenu, VK_INSERT, 0);
		TransparencyBinding = Hotkey::Read(s, LIT("TransparencyBinding"), LIT("TransparencyKey"), Hotkey::LegacyUtility, VK_F10, Hotkey::AllowOff);
		ExitBinding = Hotkey::Read(s, LIT("ExitBinding"), LIT("ExitKey"), Hotkey::LegacyUtility, VK_END, Hotkey::AllowOff);
		PanicMode = s.value(LIT("PanicMode"), PanicMode);
		PanicBinding = Hotkey::Read(s, LIT("PanicBinding"), LIT("PanicKey"), Hotkey::LegacyPanic, Hotkey::Off, Hotkey::AllowOff);
		ReattachBinding = Hotkey::Read(s, LIT("ReattachBinding"), LIT("ReattachKey"), Hotkey::LegacyUtility, Hotkey::Off, Hotkey::AllowOff);
		MemWriteMaster = s.value(LIT("MemWriteMaster"), false);
		CustomCameraDistance = s.value(LIT("CustomCameraDistance"), CustomCameraDistance);
		CameraDistance = s.value(LIT("CameraDistance"), CameraDistance);
		FovChanger = s.value(LIT("FovChanger"), FovChanger);
		if (s.contains(LIT("fov_on"))) FovChanger = s.value(LIT("fov_on"), FovChanger);
		CameraFov = s.value(LIT("CameraFov"), CameraFov);
		if (s.contains(LIT("fov_value"))) CameraFov = s.value(LIT("fov_value"), CameraFov);
		FontName = s.value(LIT("FontName"), FontName);
		if (s.contains(LIT("MenuWindow")))
			MenuWindow.FromJson(s[LIT("MenuWindow")]);
		if (s.contains(LIT("RadarWindow")))
			RadarWindow.FromJson(s[LIT("RadarWindow")]);
		if (s.contains(LIT("AlertWindow")))
			AlertWindow.FromJson(s[LIT("AlertWindow")]);
		StatusPanelWindow = {};
		FullMapRoleCounterWindow = {};
		MinimapRoleCounterWindow = {};
		if (s.contains(LIT("StatusPanelWindow")))
			StatusPanelWindow.FromJson(s[LIT("StatusPanelWindow")]);
		if (s.contains(LIT("FullMapRoleCounterWindow")))
			FullMapRoleCounterWindow.FromJson(s[LIT("FullMapRoleCounterWindow")]);
		if (s.contains(LIT("MinimapRoleCounterWindow")))
			MinimapRoleCounterWindow.FromJson(s[LIT("MinimapRoleCounterWindow")]);
		FromJsonColour(j, LIT("BackgroundColour"), &BackgroundColour);
		FromJsonColour(j, LIT("AccentColour"), &AccentColour);
	}
};
