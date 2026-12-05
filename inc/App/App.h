#pragma once

#include <memory>
#include <stdint.h>
#include <string>
#include <vector>

#include "App/GamePluginManager.h"
#include "Audio/SoundManager.h"
#include "Graphics/Screen.h"
#include "Input/InputController.h"
#include "Graphics/BitmapFont.h"

class Scene;
struct SDL_Window;

class App
{
public:
	static App& Singleton();
	bool Init(uint32_t width, uint32_t height, uint32_t magnification);
	void Run();
	void Shutdown();

	inline uint32_t Width() const { return mScreen.Width(); }
	inline uint32_t Height() const { return mScreen.Height(); }

	void PushScene(std::unique_ptr<Scene> scene);
	void PopScene();
	Scene* TopScene(); // current scene

	void TogglePauseMenu();
	void ResumeFromPauseMenu();
	void QuitCurrentGame();
	void Quit();

	static const std::string& GetBasePath();
	inline const BitmapFont& GetFont() const { return mFont; }
	inline SoundManager& GetSoundManager() { return mSoundManager; }
	inline GamePluginManager& GetPluginManager() { return mPluginManager; }

private:
	Screen mScreen;
	SoundManager mSoundManager;
	GamePluginManager mPluginManager;
	SDL_Window* mnoptrWindow;

	std::vector<std::unique_ptr<Scene>> mSceneStack;
	InputController mInputController;
	BitmapFont mFont;
	bool mIsRunning = false;
	bool mPauseMenuActive = false;
};