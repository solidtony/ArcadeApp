#pragma once

#include <cstdint>
#include <string>

#include "Games/PacLoversConfig.h"
#include "Scenes/Scene.h"

class PacLoversNetworkConfigScene : public Scene
{
public:
	PacLoversNetworkConfigScene();

	virtual void Init() override;
	virtual void Update(uint32_t dt) override;
	virtual void Draw(Screen& theScreen) override;
	virtual const std::string& GetSceneName() const override;

private:
	void ParseIpToOctets();
	std::string FormatIpFromOctets() const;
	void AdjustValue(int delta);
	void SaveAndExit();

	PacLoversNetworkConfig mConfig;
	int mOctets[4];
	int mPortDigits[5];
	int mSelectedRow; // 0 = IP, 1 = Port, 2 = Role, 3 = Save
	int mSubCursor;   // 0..3 for IP octets, 0..4 for Port digits
	bool mEditing;
	uint32_t mBlinkTimer;
};
