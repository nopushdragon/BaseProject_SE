#include "stdafx.h"
#include "TitleScreen.h"
#include "EnvironmentArt.h"
#include <utility>

namespace
{
    // Authored image button bounds on the 1600x900 canvas.
    constexpr SpriteUI::ImageRect menuButtons[] = {{592, 504, 416, 104}, {592, 639, 416, 104}};
    constexpr SpriteUI::ImageRect confirmButtons[] = {{428, 563, 334, 84}, {840, 563, 334, 84}};

    struct Viewport
    {
        int x, y, w, h;
    };

    Viewport Canvas(int width, int height)
    {
        float scale = std::min(width / 1600.f, height / 900.f);
        int w = std::max(1, int(1600 * scale)), h = std::max(1, int(900 * scale));
        return {(width - w) / 2, (height - h) / 2, w, h};
    }
} // namespace

TitleScreen::TitleScreen(std::filesystem::path file) : saveFile(std::move(file))
{
    const wchar_t* names[] = {L"title-screen.png", L"title-confirm.png"};
    try
    {
        glGenTextures(GLsizei(images.size()), images.data());
        glActiveTexture(GL_TEXTURE0);
        for (size_t i = 0; i < images.size(); ++i)
        {
            auto image = proto::ReadAssetPng(names[i]);
            glBindTexture(GL_TEXTURE_2D, images[i]);
            glTexImage2D(GL_TEXTURE_2D,
                         0,
                         GL_RGBA8,
                         image.width,
                         image.height,
                         0,
                         GL_RGBA,
                         GL_UNSIGNED_BYTE,
                         image.rgba.data());
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }
        Refresh();
        selected = hasSave ? 1 : 0;
    }
    catch (...)
    {
        glDeleteTextures(GLsizei(images.size()), images.data());
        throw;
    }
}

TitleScreen::~TitleScreen()
{
    glDeleteTextures(GLsizei(images.size()), images.data());
}

void TitleScreen::Refresh()
{
    std::error_code result;
    hasSave = std::filesystem::exists(saveFile, result);
    // An inaccessible slot still requires explicit overwrite confirmation.
    hasSave = hasSave || bool(result);
}

int TitleScreen::Hit(int x, int y, int width, int height) const
{
    const auto view = Canvas(width, height);
    float px = float(x - view.x) * 1600 / view.w;
    float py = float(y - view.y) * 900 / view.h;
    const auto& buttons = confirming ? confirmButtons : menuButtons;
    for (int i = 0; i < 2; ++i)
    {
        const auto& b = buttons[i];
        if (px >= b.x && px < b.x + b.w && py >= b.y && py < b.y + b.h)
        {
            return i;
        }
    }
    return -1;
}

void TitleScreen::Pointer(int x, int y, int width, int height)
{
    int hit = Hit(x, y, width, height);
    if (hit >= 0 && (confirming || hit == 0 || hasSave))
    {
        selected = hit;
    }
}

TitleScreen::Action TitleScreen::Click(int x, int y, int width, int height)
{
    return Activate(Hit(x, y, width, height));
}

TitleScreen::Action TitleScreen::Command(unsigned char key)
{
    if (key == '\t')
    {
        selected = (confirming || hasSave) ? 1 - selected : 0;
    }
    if (key == '\r')
    {
        return Activate(selected);
    }
    return Action::None;
}

TitleScreen::Action TitleScreen::Activate(int button)
{
    if (button < 0)
    {
        return Action::None;
    }
    Refresh();
    error.clear();
    if (confirming)
    {
        if (button == 1)
        {
            return Action::NewGame;
        }
        Cancel();
        return Action::None;
    }
    if (button == 1)
    {
        return hasSave ? Action::Continue : Action::None;
    }
    if (hasSave)
    {
        confirming = true;
        selected = 0;
        return Action::None;
    }
    return Action::NewGame;
}

bool TitleScreen::Cancel()
{
    if (!confirming)
    {
        return false;
    }
    confirming = false;
    selected = 0;
    return true;
}

void TitleScreen::Error(const std::wstring& message)
{
    confirming = false;
    error = message;
    Refresh();
}

unsigned TitleScreen::Draw(SpriteUI& ui, int width, int height)
{
    const auto view = Canvas(width, height);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_FRAMEBUFFER_SRGB);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glClearColor(.018f, .024f, .026f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glViewport(view.x, height - view.y - view.h, view.w, view.h);
    ui.Begin();
    ui.Image(images[0],
             {0, 0, 1600, 900},
             {0, 0, 1, 1},
             confirming ? proto::V3{.32f, .32f, .32f} : proto::V3{1, 1, 1});
    if (confirming)
    {
        ui.Image(images[1], {0, 0, 1600, 900});
    }
    const auto& buttons = confirming ? confirmButtons : menuButtons;
    const auto& b = buttons[selected];
    ui.Image(images[confirming ? 1 : 0],
             b,
             {b.x / 1600, b.y / 900, b.w / 1600, b.h / 900},
             {1.15f, 1.15f, 1.15f});
    if (!confirming && !hasSave)
    {
        const auto& disabled = menuButtons[1];
        ui.Image(images[0],
                 disabled,
                 {disabled.x / 1600, disabled.y / 900, disabled.w / 1600, disabled.h / 900},
                 {.36f, .36f, .36f});
    }
    if (!error.empty())
    {
        ui.Text(340, 786, 920, 90, error, 21, {1.f, .84f, .65f});
    }
    unsigned calls = ui.End();
    glUseProgram(0);
    glViewport(0, 0, width, height);
    return calls;
}
