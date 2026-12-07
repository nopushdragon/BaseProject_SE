#pragma once
#include "SpriteUI.h"
#include <array>
#include <filesystem>

class TitleScreen
{
public:

    enum class Action
    {
        None,
        NewGame,
        Continue
    };

    explicit TitleScreen(std::filesystem::path saveFile);
    ~TitleScreen();
    TitleScreen(const TitleScreen&) = delete;
    TitleScreen& operator=(const TitleScreen&) = delete;
    unsigned Draw(SpriteUI& ui, int width, int height);
    void Pointer(int x, int y, int width, int height);
    Action Click(int x, int y, int width, int height);
    Action Command(unsigned char key);
    bool Cancel();
    void Error(const std::wstring& message);

    const std::filesystem::path& SaveFile() const
    {
        return saveFile;
    }

private:

    std::filesystem::path saveFile;
    std::array<GLuint, 2> images{};
    bool hasSave = false, confirming = false;
    int selected = 0;
    std::wstring error;
    void Refresh();
    int Hit(int x, int y, int width, int height) const;
    Action Activate(int button);
};
