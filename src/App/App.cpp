#include "App/App.h"

#include <SDL.h>

#include <cassert>
#include <iostream>

#include "Scenes/ArcadeScene.h"
#include "Scenes/PauseMenuScene.h"

App& App::Singleton()
{
	static App theApp;
	return theApp;
}

bool App::Init(uint32_t width, uint32_t height, uint32_t magnification)
{
	if (!mFont.Load("ArcadeFont"))
	{
		std::cout << "Failed to load arcade font!" << std::endl;
		return false;
	}

	mnoptrWindow = mScreen.Init(width, height, magnification);
	mSoundManager.Init();
	mPluginManager.LoadPlugins(GetBasePath() + "games");

	std::unique_ptr<ArcadeScene> arcadeScene = std::make_unique<ArcadeScene>();

	PushScene(std::move(arcadeScene));

	if (mPluginManager.GetPlugins().size() == 1)
	{
		if (auto singleGameScene = mPluginManager.CreateScene(0))
		{
			PushScene(std::move(singleGameScene));
		}
	}

	return (mnoptrWindow != nullptr);
}

void App::Run()
{
	if (mnoptrWindow != nullptr)
	{
		mIsRunning = true;

		uint32_t lastTick = SDL_GetTicks();
		uint32_t currentTick = lastTick;

		uint32_t dt = 10; // Update scene every 10ms
		uint32_t accumulator = 0;

		mInputController.Init([this](uint32_t dt, InputState state)
		{
			mIsRunning = false;
		});

		mInputController.SetEscapeAction([this](uint32_t dt, InputState state)
		{
			TogglePauseMenu();
		});

		while (mIsRunning)
		{
			currentTick = SDL_GetTicks();
			uint32_t frameTime = currentTick - lastTick;

			if (frameTime > 300)
			{
				frameTime = 300;
			}

			lastTick = currentTick;

			accumulator += frameTime; // Number of total ticks

			// Input
			mInputController.Update(dt);

			if (!mIsRunning)
			{
				break;
			}

			Scene* topScene = App::TopScene();
			assert(topScene && "Must have a scene");

			if (topScene)
			{
				// Update
				while (accumulator >= dt)
				{
					// Update current scene by dt
					topScene->Update(dt);
					accumulator -= dt;
				}

				// Render
				topScene->Draw(mScreen);
			}

			mScreen.SwapScreens();
		}

		Shutdown();
	}
}

void App::TogglePauseMenu()
{
	if (mPauseMenuActive)
	{
		ResumeFromPauseMenu();
		return;
	}

	PauseMenuMode mode = (mSceneStack.size() <= 1)
		? PauseMenuMode::GAME_SELECT
		: PauseMenuMode::IN_GAME;

	mSoundManager.SetPaused(true);
	mPauseMenuActive = true;
	PushScene(std::make_unique<PauseMenuScene>(mode));
}

void App::ResumeFromPauseMenu()
{
	if (!mPauseMenuActive)
	{
		return;
	}

	mPauseMenuActive = false;
	PopScene();
	mSoundManager.SetPaused(false);
}

void App::QuitCurrentGame()
{
	mPauseMenuActive = false;
	mSoundManager.StopAll();
	mSoundManager.SetPaused(false);

	if (mPluginManager.GetPlugins().size() <= 1)
	{
		Quit();
		return;
	}

	while (mSceneStack.size() > 1)
	{
		mSceneStack.pop_back();
	}

	if (TopScene())
	{
		mInputController.SetGameController(TopScene()->GetGameController());
		SDL_SetWindowTitle(mnoptrWindow, TopScene()->GetSceneName().c_str());
	}
}

void App::Quit()
{
	mIsRunning = false;
	mPauseMenuActive = false;
}

void App::Shutdown()
{
	mIsRunning = false;
	mPauseMenuActive = false;
	mSceneStack.clear();
	mSoundManager.Shutdown();
	mPluginManager.Shutdown();
	mScreen.Shutdown();
	mnoptrWindow = nullptr;
}

void App::PushScene(std::unique_ptr<Scene> scene)
{
	assert(scene && "Don't push nullptr");
	{
		scene->Init();
		mInputController.SetGameController(scene->GetGameController());
		mSceneStack.emplace_back(std::move(scene));
		SDL_SetWindowTitle(mnoptrWindow, TopScene()->GetSceneName().c_str());
	}
}

void App::PopScene()
{
	if (mSceneStack.size() > 1)
	{
		mSceneStack.pop_back();
	}

	if (TopScene())
	{
		mInputController.SetGameController(TopScene()->GetGameController());
		SDL_SetWindowTitle(mnoptrWindow, TopScene()->GetSceneName().c_str());
	}
}

Scene* App::TopScene()
{
	if (mSceneStack.empty())
	{
		return nullptr;
	}

	return mSceneStack.back().get();
}

const std::string& App::GetBasePath()
{
	static std::string basePath = []() -> std::string
	{
		char* rawPath = SDL_GetBasePath();
		if (rawPath != nullptr)
		{
			std::string path(rawPath);
			SDL_free(rawPath);
			return path;
		}
		return "./";
	}();

	return basePath;
}