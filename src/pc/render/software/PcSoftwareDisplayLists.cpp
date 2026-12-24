#include "pc/render/software/PcSoftwareDisplayLists.h"

#if PLATFORM_PC

#include <array>
#include <cstring>
#include <memory>
#include <vector>

#include "pc/render/software/PcSoftwareInternal.h"
#include "pc/render/software/PcSoftwareRasterizer.h"
#include "pc/render/software/PcSoftwareTextures.h"

namespace
{
enum class CommandType
{
    DrawMesh,
    CallList,
    BindTexture,
    Color,
    MatrixMode,
    LoadIdentity,
    PushMatrix,
    PopMatrix,
    Translate,
    Rotate,
    Scale
};

struct DisplayCommand
{
    CommandType type = CommandType::DrawMesh;
    int integer = 0;
    std::array<float, 4> values{{0.0f, 0.0f, 0.0f, 0.0f}};

    // Mesh payload
    std::vector<unsigned char> meshData;
    int stride = 0;
    int first = 0;
    int count = 0;
    RenderPrimitive primitive = RenderPrimitive::Triangles;
    bool positionShort = false;
    bool hasTexture = false;
    int texCoordOffset = 0;
    bool hasColor = false;
    int colorOffset = 0;
    bool hasNormals = false;
    int normalOffset = 0;
    bool hasBrightness = false;
    int brightnessOffset = 0;
};

struct DisplayListRecord
{
    std::vector<DisplayCommand> commands;
};

std::vector<DisplayListRecord> g_lists(1);
int g_nextList = 1;
int g_recordingList = 0;

DisplayListRecord* getRecord(int list)
{
    if (list <= 0 || static_cast<std::size_t>(list) >= g_lists.size())
        return nullptr;
    return &g_lists[static_cast<std::size_t>(list)];
}

std::vector<DisplayCommand>* recordingCommands()
{
    if (g_recordingList <= 0)
        return nullptr;
    DisplayListRecord* rec = getRecord(g_recordingList);
    return rec != nullptr ? &rec->commands : nullptr;
}
}

void pcSoftwareBeginDisplayList(int list)
{
    if (list <= 0)
        return;
    if (static_cast<std::size_t>(list) >= g_lists.size())
        g_lists.resize(static_cast<std::size_t>(list) + 1);

    g_lists[static_cast<std::size_t>(list)].commands.clear();
    g_recordingList = list;
}

void pcSoftwareEndDisplayList()
{
    g_recordingList = 0;
}

bool pcSoftwareDisplayListRecording()
{
    return g_recordingList > 0;
}

void pcSoftwareCallDisplayList(int list)
{
    if (list <= 0)
        return;

    if (g_recordingList > 0)
    {
        auto* cmds = recordingCommands();
        if (cmds != nullptr)
        {
            DisplayCommand cmd;
            cmd.type = CommandType::CallList;
            cmd.integer = list;
            cmds->push_back(cmd);
        }
        return;
    }

    DisplayListRecord* rec = getRecord(list);
    if (rec == nullptr || rec->commands.empty())
        return;

    auto& state = pcSoftwareState();

    for (const auto& cmd : rec->commands)
    {
        switch (cmd.type)
        {
        case CommandType::DrawMesh:
        {
            RenderInterleavedMesh view;
            view.data = cmd.meshData.data();
            view.stride = cmd.stride;
            view.first = cmd.first;
            view.count = cmd.count;
            view.primitive = cmd.primitive;
            view.positionShort = cmd.positionShort;
            view.hasTexture = cmd.hasTexture;
            view.texCoordOffset = cmd.texCoordOffset;
            view.hasColor = cmd.hasColor;
            view.colorOffset = cmd.colorOffset;
            view.hasNormals = cmd.hasNormals;
            view.normalOffset = cmd.normalOffset;
            view.hasBrightness = cmd.hasBrightness;
            view.brightnessOffset = cmd.brightnessOffset;
            pcSoftwareDrawInterleaved(view);
            break;
        }
        case CommandType::CallList:
            pcSoftwareCallDisplayList(cmd.integer);
            break;
        case CommandType::BindTexture:
            pcSoftwareBindTexture(state.activeTextureUnit, cmd.integer);
            break;
        case CommandType::Color:
            state.currentColor = cmd.values;
            break;
        case CommandType::MatrixMode:
            state.matrixMode = static_cast<RenderMatrixMode>(cmd.integer);
            break;
        case CommandType::LoadIdentity:
            if (state.matrixMode == RenderMatrixMode::ModelView)
                state.modelView.top() = pcSoftwareMatrixIdentity();
            else if (state.matrixMode == RenderMatrixMode::Projection)
                state.projection.top() = pcSoftwareMatrixIdentity();
            else if (state.activeTextureUnit >= 0 && state.activeTextureUnit < 2)
                state.textureMatrices[state.activeTextureUnit].top() = pcSoftwareMatrixIdentity();
            pcSoftwareMarkMvpDirty();
            break;
        case CommandType::PushMatrix:
            if (state.matrixMode == RenderMatrixMode::ModelView)
                state.modelView.values.push_back(state.modelView.top());
            else if (state.matrixMode == RenderMatrixMode::Projection)
                state.projection.values.push_back(state.projection.top());
            else if (state.activeTextureUnit >= 0 && state.activeTextureUnit < 2)
                state.textureMatrices[state.activeTextureUnit].values.push_back(state.textureMatrices[state.activeTextureUnit].top());
            break;
        case CommandType::PopMatrix:
            if (state.matrixMode == RenderMatrixMode::ModelView && state.modelView.values.size() > 1)
                state.modelView.values.pop_back();
            else if (state.matrixMode == RenderMatrixMode::Projection && state.projection.values.size() > 1)
                state.projection.values.pop_back();
            else if (state.activeTextureUnit >= 0 && state.activeTextureUnit < 2 &&
                     state.textureMatrices[state.activeTextureUnit].values.size() > 1)
                state.textureMatrices[state.activeTextureUnit].values.pop_back();
            pcSoftwareMarkMvpDirty();
            break;
        case CommandType::Translate:
            if (state.matrixMode == RenderMatrixMode::ModelView)
                state.modelView.top() = pcSoftwareMatrixMultiply(state.modelView.top(), pcSoftwareMatrixTranslation(cmd.values[0], cmd.values[1], cmd.values[2]));
            else if (state.matrixMode == RenderMatrixMode::Projection)
                state.projection.top() = pcSoftwareMatrixMultiply(state.projection.top(), pcSoftwareMatrixTranslation(cmd.values[0], cmd.values[1], cmd.values[2]));
            pcSoftwareMarkMvpDirty();
            break;
        case CommandType::Rotate:
            if (state.matrixMode == RenderMatrixMode::ModelView)
                state.modelView.top() = pcSoftwareMatrixMultiply(state.modelView.top(), pcSoftwareMatrixRotation(cmd.values[0], cmd.values[1], cmd.values[2], cmd.values[3]));
            else if (state.matrixMode == RenderMatrixMode::Projection)
                state.projection.top() = pcSoftwareMatrixMultiply(state.projection.top(), pcSoftwareMatrixRotation(cmd.values[0], cmd.values[1], cmd.values[2], cmd.values[3]));
            pcSoftwareMarkMvpDirty();
            break;
        case CommandType::Scale:
            if (state.matrixMode == RenderMatrixMode::ModelView)
                state.modelView.top() = pcSoftwareMatrixMultiply(state.modelView.top(), pcSoftwareMatrixScale(cmd.values[0], cmd.values[1], cmd.values[2]));
            else if (state.matrixMode == RenderMatrixMode::Projection)
                state.projection.top() = pcSoftwareMatrixMultiply(state.projection.top(), pcSoftwareMatrixScale(cmd.values[0], cmd.values[1], cmd.values[2]));
            pcSoftwareMarkMvpDirty();
            break;
        }
    }
}

void pcSoftwareCallDisplayLists(int count, const int* lists)
{
    if (lists == nullptr || count <= 0)
        return;
    for (int i = 0; i < count; ++i)
        pcSoftwareCallDisplayList(lists[i]);
}

int pcSoftwareGenerateDisplayLists(int count)
{
    if (count <= 0)
        return 0;

    const int first = g_nextList;
    g_nextList += count;
    if (static_cast<std::size_t>(g_nextList) > g_lists.size())
        g_lists.resize(static_cast<std::size_t>(g_nextList));

    for (int i = 0; i < count; ++i)
        g_lists[static_cast<std::size_t>(first + i)].commands.clear();

    return first;
}

void pcSoftwareDeleteDisplayLists(int first, int count)
{
    if (first <= 0 || count <= 0)
        return;
    for (int i = 0; i < count; ++i)
    {
        const int id = first + i;
        if (static_cast<std::size_t>(id) < g_lists.size())
            g_lists[static_cast<std::size_t>(id)].commands.clear();
    }
}

void pcSoftwareResetDisplayLists()
{
    g_lists.clear();
    g_lists.resize(1);
    g_nextList = 1;
    g_recordingList = 0;
}

void pcSoftwareRecordDraw(const RenderInterleavedMesh& mesh)
{
    auto* cmds = recordingCommands();
    if (cmds == nullptr || mesh.data == nullptr || mesh.count <= 0 || mesh.stride <= 0)
        return;

    DisplayCommand cmd;
    cmd.type = CommandType::DrawMesh;
    cmd.stride = mesh.stride;
    cmd.first = 0;
    cmd.count = mesh.count;
    cmd.primitive = mesh.primitive;
    cmd.positionShort = mesh.positionShort;
    cmd.hasTexture = mesh.hasTexture;
    cmd.texCoordOffset = mesh.texCoordOffset;
    cmd.hasColor = mesh.hasColor;
    cmd.colorOffset = mesh.colorOffset;
    cmd.hasNormals = mesh.hasNormals;
    cmd.normalOffset = mesh.normalOffset;
    cmd.hasBrightness = mesh.hasBrightness;
    cmd.brightnessOffset = mesh.brightnessOffset;

    const unsigned char* src = static_cast<const unsigned char*>(mesh.data) +
                               static_cast<std::size_t>(mesh.first) * mesh.stride;
    const std::size_t bytes = static_cast<std::size_t>(mesh.count) * mesh.stride;
    cmd.meshData.resize(bytes);
    std::memcpy(cmd.meshData.data(), src, bytes);

    cmds->push_back(std::move(cmd));
}

void pcSoftwareRecordTranslate(float x, float y, float z)
{
    auto* cmds = recordingCommands();
    if (cmds == nullptr) return;
    DisplayCommand cmd;
    cmd.type = CommandType::Translate;
    cmd.values = {{x, y, z, 0.0f}};
    cmds->push_back(cmd);
}

void pcSoftwareRecordRotate(float angle, float x, float y, float z)
{
    auto* cmds = recordingCommands();
    if (cmds == nullptr) return;
    DisplayCommand cmd;
    cmd.type = CommandType::Rotate;
    cmd.values = {{angle, x, y, z}};
    cmds->push_back(cmd);
}

void pcSoftwareRecordScale(float x, float y, float z)
{
    auto* cmds = recordingCommands();
    if (cmds == nullptr) return;
    DisplayCommand cmd;
    cmd.type = CommandType::Scale;
    cmd.values = {{x, y, z, 0.0f}};
    cmds->push_back(cmd);
}

void pcSoftwareRecordPushMatrix()
{
    auto* cmds = recordingCommands();
    if (cmds == nullptr) return;
    DisplayCommand cmd;
    cmd.type = CommandType::PushMatrix;
    cmds->push_back(cmd);
}

void pcSoftwareRecordPopMatrix()
{
    auto* cmds = recordingCommands();
    if (cmds == nullptr) return;
    DisplayCommand cmd;
    cmd.type = CommandType::PopMatrix;
    cmds->push_back(cmd);
}

void pcSoftwareRecordLoadIdentity()
{
    auto* cmds = recordingCommands();
    if (cmds == nullptr) return;
    DisplayCommand cmd;
    cmd.type = CommandType::LoadIdentity;
    cmds->push_back(cmd);
}

void pcSoftwareRecordMatrixMode(RenderMatrixMode mode)
{
    auto* cmds = recordingCommands();
    if (cmds == nullptr) return;
    DisplayCommand cmd;
    cmd.type = CommandType::MatrixMode;
    cmd.integer = static_cast<int>(mode);
    cmds->push_back(cmd);
}

void pcSoftwareRecordBindTexture(int texture)
{
    auto* cmds = recordingCommands();
    if (cmds == nullptr) return;
    DisplayCommand cmd;
    cmd.type = CommandType::BindTexture;
    cmd.integer = texture;
    cmds->push_back(cmd);
}

void pcSoftwareRecordColor4f(float r, float g, float b, float a)
{
    auto* cmds = recordingCommands();
    if (cmds == nullptr) return;
    DisplayCommand cmd;
    cmd.type = CommandType::Color;
    cmd.values = {{r, g, b, a}};
    cmds->push_back(cmd);
}

void pcSoftwareRecordColor3f(float r, float g, float b)
{
    pcSoftwareRecordColor4f(r, g, b, 1.0f);
}

#endif
