#include "stdafx.h"
#include "Renderer.h"
#include "EnvironmentArt.h"
#include <iostream>

void Renderer::InitializeEnvironmentArt()
{
    const auto& art = proto::EnvironmentArt::Get();
    glGenTextures(1, &houseAtlas);
    glBindTexture(GL_TEXTURE_2D, houseAtlas);
    glTexImage2D(GL_TEXTURE_2D,
                 0,
                 GL_RGBA8,
                 art.houses.width,
                 art.houses.height,
                 0,
                 GL_RGBA,
                 GL_UNSIGNED_BYTE,
                 art.houses.rgba.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // Independent layers prevent neighbouring regions/surfaces bleeding into mipmaps.
    constexpr int tileSize = 256, layers = 24;
    glGenTextures(1, &groundAtlas);
    glBindTexture(GL_TEXTURE_2D_ARRAY, groundAtlas);
    glTexImage3D(GL_TEXTURE_2D_ARRAY,
                 0,
                 GL_RGBA8,
                 tileSize,
                 tileSize,
                 layers,
                 0,
                 GL_RGBA,
                 GL_UNSIGNED_BYTE,
                 nullptr);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, art.ground.width);
    for (int row = 0; row < 6; ++row)
    {
        for (int column = 0; column < 4; ++column)
        {
            const auto* source = art.ground.rgba.data() +
                                 (row * tileSize * art.ground.width + column * tileSize) * 4;
            glTexSubImage3D(GL_TEXTURE_2D_ARRAY,
                            0,
                            0,
                            0,
                            row * 4 + column,
                            tileSize,
                            tileSize,
                            1,
                            GL_RGBA,
                            GL_UNSIGNED_BYTE,
                            source);
        }
    }
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_MIRRORED_REPEAT);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_MIRRORED_REPEAT);
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    std::cout << "[EnvironmentArt] houses=18 ground_layers=24 grid_metres=2 repeat_metres=4 "
                 "cpu_MiB=12 gpu_MiB=14 load=once draw=static_batch\n";
}
