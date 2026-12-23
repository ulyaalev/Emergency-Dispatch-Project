#ifndef GUI_RENDERER_H
#define GUI_RENDERER_H

#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include "../include/Models.h"
#include "SimulationEngine.h"

// Renders the interactive cartographic map, ambulance animation, HUD, and triage sidebar
class GuiRenderer {
private:
    static constexpr float WIN_W = 1280.f;           // Total window width in pixels
    static constexpr float WIN_H = 760.f;            // Total window height in pixels
    static constexpr float MAP_W = 900.f;            // Map viewport width in pixels
    static constexpr float SIDEBAR_X = 900.f;        // Left x-coordinate of sidebar panel
    static constexpr float SIDEBAR_W = 380.f;        // Sidebar panel width in pixels
    static constexpr float SPREAD_FACTOR = 1.60f;    // Wide spacing so all 15 hospitals & junctions stay apart
    static constexpr float IDLE_OVERVIEW_ZOOM = 1.00f; // Fills entire 900x760 map grid edge-to-edge on open
    static constexpr float MIN_ZOOM = 0.25f;         // Minimum zoom level
    static constexpr float MAX_ZOOM = 3.20f;         // Maximum zoom level
    static constexpr int MAX_LOG_LINES = 24;         // Capacity of circular status log buffer
    static constexpr int MAX_SNAPSHOT = 64;          // Max patients fetched in triage snapshot
    static constexpr float AUTO_COMPLETE_DELAY = 2.5f; // Delay at hospital before auto-completing dispatch
    static constexpr float TOAST_DURATION = 3.f;     // Duration of top emergency toast banner

    sf::Font font;                                   // Loaded UI font face
    bool fontLoaded;                                 // True when a valid font file is loaded

    sf::SoundBuffer alertBuffer;                     // PCM buffer for emergency alert chime
    sf::SoundBuffer arrivalBuffer;                   // PCM buffer for hospital arrival chime
    sf::Sound* alertSound;                           // Sound instance for emergency alerts
    sf::Sound* arrivalSound;                         // Sound instance for arrival chime
    bool audioReady;                                 // True when audio buffers are initialized
    sf::SoundBuffer sirenBuffer;                     // PCM buffer for looping ambulance siren
    sf::Sound* sirenSound;                           // Sound instance for ambulance siren
    bool sirenMuted;                                 // Mute toggle state controlled by [M]
    bool sirenPlaying;                               // Tracks whether siren is currently playing

    float zoomLevel;                                 // Current zoom multiplier for map view
    float panX;                                      // Horizontal camera pan offset in pixels
    float panY;                                      // Vertical camera pan offset in pixels
    bool manualCamera;                               // True when user manually pans or zooms
    bool cameraInitialized;                          // True after initial camera framing
    bool isDraggingMap;                              // True while left-dragging the map
    float lastMouseX;                                // Previous pointer x during map drag
    float lastMouseY;                                // Previous pointer y during map drag
    float hoverMouseX;                               // Current pointer x for hover states
    float hoverMouseY;                               // Current pointer y for hover states

    float mapMinX;                                   // Minimum world x across graph nodes
    float mapMaxX;                                   // Maximum world x across graph nodes
    float mapMinY;                                   // Minimum world y across graph nodes
    float mapMaxY;                                   // Maximum world y across graph nodes
    float baseScale;                                 // Base scale fitting expanded map into pane

    float elapsedTime;                               // Total elapsed simulation time in seconds
    float sirenTimer;                                // Timer for flashing light bar animation
    float beaconPulse;                               // Phase accumulator for pulsing target beacon
    bool wasDispatchActive;                          // Tracks previous frame's active dispatch flag
    int activeDispatchPatientId;                     // ID of currently dispatched patient
    float ambulanceProgress;                         // Normalized [0..1] progress along route
    float totalRouteKm;                              // Total distance of active route in km
    float ambulanceX;                                // Current world x of ambulance van
    float ambulanceY;                                // Current world y of ambulance van
    float ambulanceAngleDeg;                         // Heading angle of ambulance in degrees
    float ambulanceSpeedKmh;                         // Display speed of ambulance in km/h
    bool arrivedAtHospital;                          // True once ambulance reaches destination
    bool loggedHalfway;                              // Ensures halfway log entry fires once
    float arrivedTimer;                              // Elapsed seconds after arriving at hospital
    float toastTimer;                                // Remaining display time for toast banner
    int toastSeverity;                               // Severity score of latest toast event
    char toastText[96];                              // Text shown in top toast banner
    bool searchMode;                                 // True while typing a patient ID to search
    char searchBuf[8];                               // Digits typed so far
    int searchLen;                                   // Number of digits typed
    bool showHistory;                                // True while the treated-patients panel is open

    char logLines[MAX_LOG_LINES][96];                // Fixed-buffer status log lines (zero STL)
    int logCount;                                    // Number of stored log entries

    sf::FloatRect btnZoomInRect;                     // Hitbox for '+' zoom button
    sf::FloatRect btnZoomOutRect;                    // Hitbox for '-' zoom button
    sf::FloatRect btnAutoCamRect;                    // Hitbox for '[A]' auto-frame button
    sf::FloatRect btnDispatchRect;                   // Hitbox for 'Dispatch Next [D]' button
    sf::FloatRect btnCompleteRect;                   // Hitbox for 'Complete [C]' button
    sf::FloatRect symptomRowRects[3];                // Hitboxes for symptom trigger buttons

    // Writes a 16-bit unsigned integer in little-endian byte order
    static void writeU16(std::uint8_t* dst, std::uint16_t val) {
        dst[0] = static_cast<std::uint8_t>(val & 0xFFu);
        dst[1] = static_cast<std::uint8_t>((val >> 8) & 0xFFu);
    }

    // Writes a 32-bit unsigned integer in little-endian byte order
    static void writeU32(std::uint8_t* dst, std::uint32_t val) {
        dst[0] = static_cast<std::uint8_t>(val & 0xFFu);
        dst[1] = static_cast<std::uint8_t>((val >> 8) & 0xFFu);
        dst[2] = static_cast<std::uint8_t>((val >> 16) & 0xFFu);
        dst[3] = static_cast<std::uint8_t>((val >> 24) & 0xFFu);
    }

    // Builds an in-memory mono 16-bit PCM WAV chime without STL containers
    bool buildToneWav(sf::SoundBuffer& outBuffer, float freqA, float freqB) {
        const std::uint32_t sampleRate = 22050u;
        const std::uint32_t numSamples = 4410u;
        const std::uint32_t dataBytes = numSamples * 2u;
        std::uint8_t wav[44u + 4410u * 2u];

        wav[0] = 'R'; wav[1] = 'I'; wav[2] = 'F'; wav[3] = 'F';
        writeU32(wav + 4, 36u + dataBytes);
        wav[8] = 'W'; wav[9] = 'A'; wav[10] = 'V'; wav[11] = 'E';
        wav[12] = 'f'; wav[13] = 'm'; wav[14] = 't'; wav[15] = ' ';
        writeU32(wav + 16, 16u);
        writeU16(wav + 20, 1u);
        writeU16(wav + 22, 1u);
        writeU32(wav + 24, sampleRate);
        writeU32(wav + 28, sampleRate * 2u);
        writeU16(wav + 32, 2u);
        writeU16(wav + 34, 16u);
        wav[36] = 'd'; wav[37] = 'a'; wav[38] = 't'; wav[39] = 'a';
        writeU32(wav + 40, dataBytes);

        const float twoPi = 6.2831853f;
        for (std::uint32_t i = 0; i < numSamples; i++) {
            float t = static_cast<float>(i) / static_cast<float>(sampleRate);
            float f = (i < numSamples / 2u) ? freqA : freqB;
            float env = 1.f;
            if (i < 220u) env = static_cast<float>(i) / 220.f;
            else if (i > numSamples - 600u) env = static_cast<float>(numSamples - i) / 600.f;
            float s = std::sin(twoPi * f * t) * env * 0.25f;
            std::int16_t pcm = static_cast<std::int16_t>(s * 32767.f);
            writeU16(wav + 44u + i * 2u, static_cast<std::uint16_t>(pcm));
        }

        return outBuffer.loadFromMemory(wav, sizeof(wav));
    }

    // Builds a 2-second looping two-harmonic siren wail in memory
    bool buildSirenWav(sf::SoundBuffer& outBuffer) {
        const std::uint32_t sampleRate = 22050u;
        const std::uint32_t numSamples = sampleRate * 2u;
        const std::uint32_t dataBytes = numSamples * 2u;
        const std::uint32_t totalBytes = 44u + dataBytes;
        std::uint8_t* wav = new std::uint8_t[totalBytes];

        wav[0] = 'R'; wav[1] = 'I'; wav[2] = 'F'; wav[3] = 'F';
        writeU32(wav + 4, 36u + dataBytes);
        wav[8] = 'W'; wav[9] = 'A'; wav[10] = 'V'; wav[11] = 'E';
        wav[12] = 'f'; wav[13] = 'm'; wav[14] = 't'; wav[15] = ' ';
        writeU32(wav + 16, 16u);
        writeU16(wav + 20, 1u);
        writeU16(wav + 22, 1u);
        writeU32(wav + 24, sampleRate);
        writeU32(wav + 28, sampleRate * 2u);
        writeU16(wav + 32, 2u);
        writeU16(wav + 34, 16u);
        wav[36] = 'd'; wav[37] = 'a'; wav[38] = 't'; wav[39] = 'a';
        writeU32(wav + 40, dataBytes);

        const float twoPi = 6.2831853f;
        float phase = 0.f;
        for (std::uint32_t i = 0; i < numSamples; i++) {
            float t = static_cast<float>(i) / static_cast<float>(sampleRate);
            float freq = 1000.f + 350.f * std::sin(twoPi * t);
            phase += twoPi * freq / static_cast<float>(sampleRate);
            if (phase > twoPi) phase -= twoPi;

            float env = 1.f;
            if (i < 400u) env = static_cast<float>(i) / 400.f;
            else if (i > numSamples - 400u) env = static_cast<float>(numSamples - i) / 400.f;

            float s = (0.7f * std::sin(phase) + 0.3f * std::sin(2.f * phase)) * env * 0.4f;
            std::int16_t pcm = static_cast<std::int16_t>(s * 32767.f);
            writeU16(wav + 44u + i * 2u, static_cast<std::uint16_t>(pcm));
        }

        bool ok = outBuffer.loadFromMemory(wav, totalBytes);
        delete[] wav;
        return ok;
    }

    // Starts or stops the looping siren while respecting mute state
    void setSirenPlaying(bool on) {
        if (!audioReady || sirenSound == nullptr) return;
        bool want = on && !sirenMuted;
        try {
            if (want && !sirenPlaying) {
                sirenSound->play();
                sirenPlaying = true;
            } else if (!want && sirenPlaying) {
                sirenSound->stop();
                sirenPlaying = false;
            }
        } catch (...) {
            sirenPlaying = false;
        }
    }

    // Safely plays an SFML sound inside try/catch for macOS stability
    void playSafe(sf::Sound* snd) {
        if (!audioReady || snd == nullptr) return;
        try {
            if (snd->getStatus() == sf::SoundSource::Status::Playing) {
                snd->stop();
            }
            snd->play();
        } catch (...) {
            audioReady = false;
        }
    }

    // Loads the first available system or project font
    void loadFallbackFont() {
        const char* paths[9] = {
            "assets/DejaVuSans.ttf",
            "assets/arial.ttf",
            "assets/Roboto-Regular.ttf",
            "assets/font.ttf",
            "/System/Library/Fonts/Supplemental/Arial.ttf",
            "/System/Library/Fonts/Helvetica.ttc",
            "/Library/Fonts/Arial.ttf",
            "/System/Library/Fonts/SFNS.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
        };
        for (int i = 0; i < 9; i++) {
            if (font.openFromFile(paths[i])) {
                fontLoaded = true;
                return;
            }
        }
    }

    // Formats elapsed simulation timestamp as [MM:SS.mmm]
    void formatTimestamp(char* outBuf, int maxLen) const {
        int totalMs = static_cast<int>(elapsedTime * 1000.f);
        int mins = (totalMs / 60000) % 100;
        int secs = (totalMs / 1000) % 60;
        int ms = totalMs % 1000;
        std::snprintf(outBuf, maxLen, "[%02d:%02d.%03d]", mins, secs, ms);
    }

    // Computes bounding box of all graph nodes and scales to fill the full map canvas
    void computeMapBounds(const Graph& graph) {
        int n = graph.getNodeCount();
        if (n <= 0) {
            mapMinX = 0.f; mapMaxX = 800.f;
            mapMinY = 0.f; mapMaxY = 600.f;
            baseScale = 1.f;
            return;
        }

        MapNode first;
        graph.getNodeAt(0, first);
        mapMinX = mapMaxX = first.x;
        mapMinY = mapMaxY = first.y;

        for (int i = 1; i < n; i++) {
            MapNode node;
            if (graph.getNodeAt(i, node)) {
                if (node.x < mapMinX) mapMinX = node.x;
                if (node.x > mapMaxX) mapMaxX = node.x;
                if (node.y < mapMinY) mapMinY = node.y;
                if (node.y > mapMaxY) mapMaxY = node.y;
            }
        }

        float spanX = (mapMaxX - mapMinX) * SPREAD_FACTOR;
        float spanY = (mapMaxY - mapMinY) * SPREAD_FACTOR;
        if (spanX < 1.f) spanX = 1.f;
        if (spanY < 1.f) spanY = 1.f;

        float sx = (MAP_W - 120.f) / spanX;
        float sy = (WIN_H - 110.f) / spanY;
        baseScale = (sx < sy) ? sx : sy;
    }

    // Converts a world coordinate to screen space with wide node spacing
    sf::Vector2f worldToScreen(float wx, float wy) const {
        float cx = (mapMinX + mapMaxX) * 0.5f;
        float cy = (mapMinY + mapMaxY) * 0.5f;
        float ex = cx + (wx - cx) * SPREAD_FACTOR;
        float ey = cy + (wy - cy) * SPREAD_FACTOR;
        float scale = baseScale * zoomLevel;
        float sx = (MAP_W * 0.5f) + panX + (ex - cx) * scale;
        float sy = (WIN_H * 0.5f) + panY + (ey - cy) * scale;
        return {sx, sy};
    }

    // Finds the highest-priority next patient in the triage queue
    bool getHighestPriorityPatient(SimulationEngine& sim, Patient& outPatient) const {
        Patient snap[MAX_SNAPSHOT];
        int count = sim.getTriageQueue().getSnapshot(snap, MAX_SNAPSHOT);
        if (count <= 0) return false;

        int bestIdx = 0;
        for (int i = 1; i < count; i++) {
            if (snap[i].severity > snap[bestIdx].severity ||
                (snap[i].severity == snap[bestIdx].severity &&
                 snap[i].arrivalOrder < snap[bestIdx].arrivalOrder)) {
                bestIdx = i;
            }
        }
        outPatient = snap[bestIdx];
        return true;
    }

    // Shows zoomed-out full map when idle; zooms into ambulance/hospital when dispatch is active
    void updateAutoCamera(float dt, SimulationEngine& sim) {
        Graph& graph = sim.getGraph();
        if (graph.getNodeCount() <= 0) return;

        computeMapBounds(graph);
        float cx = (mapMinX + mapMaxX) * 0.5f;
        float cy = (mapMinY + mapMaxY) * 0.5f;

        float targetZoom = IDLE_OVERVIEW_ZOOM;
        float focusX = cx;
        float focusY = cy;

        if (sim.isDispatchActive()) {
            if (!arrivedAtHospital) {
                focusX = cx + (ambulanceX - cx) * SPREAD_FACTOR;
                focusY = cy + (ambulanceY - cy) * SPREAD_FACTOR;
                targetZoom = 1.52f;
            } else {
                Hospital h = sim.getTargetHospital();
                MapNode hNode;
                if (graph.getNodeById(h.nodeId, hNode)) {
                    focusX = cx + (hNode.x - cx) * SPREAD_FACTOR;
                    focusY = cy + (hNode.y - cy) * SPREAD_FACTOR;
                }
                targetZoom = 1.35f;
            }
        }

        if (targetZoom < MIN_ZOOM) targetZoom = MIN_ZOOM;
        if (targetZoom > MAX_ZOOM) targetZoom = MAX_ZOOM;

        float targetPanX = -(focusX - cx) * baseScale * targetZoom;
        float targetPanY = -(focusY - cy) * baseScale * targetZoom;

        if (!cameraInitialized) {
            zoomLevel = targetZoom;
            panX = targetPanX;
            panY = targetPanY;
            cameraInitialized = true;
        } else if (!manualCamera) {
            float alpha = 1.f - std::exp(-3.8f * dt);
            zoomLevel += (targetZoom - zoomLevel) * alpha;
            panX += (targetPanX - panX) * alpha;
            panY += (targetPanY - panY) * alpha;
        }
    }

    // Draws a solid rectangle with optional border
    void drawBox(sf::RenderTarget& target, float x, float y, float w, float h,
                 sf::Color fill, sf::Color outline = sf::Color::Transparent, float outThick = 0.f) const {
        sf::RectangleShape rect({w, h});
        rect.setPosition({x, y});
        rect.setFillColor(fill);
        if (outThick > 0.f) {
            rect.setOutlineColor(outline);
            rect.setOutlineThickness(outThick);
        }
        target.draw(rect);
    }

    // Draws centered or left-aligned text safely when font is loaded
    void drawText(sf::RenderTarget& target, const char* str, float x, float y,
                  unsigned int size, sf::Color color, bool bold = false, bool centered = false) const {
        if (!fontLoaded || str == nullptr) return;
        sf::Text txt(font, str, size);
        txt.setFillColor(color);
        if (bold) txt.setStyle(sf::Text::Bold);
        if (centered) {
            sf::FloatRect b = txt.getLocalBounds();
            txt.setOrigin({b.position.x + b.size.x * 0.5f, b.position.y + b.size.y * 0.5f});
        }
        txt.setPosition({x, y});
        target.draw(txt);
    }

    // Draws a thick line segment between two points using a rotated rectangle
    void drawSegment(sf::RenderTarget& target, sf::Vector2f a, sf::Vector2f b,
                     float thickness, sf::Color color) const {
        float dx = b.x - a.x;
        float dy = b.y - a.y;
        float len = std::sqrt(dx * dx + dy * dy);
        if (len < 0.5f) return;

        float angleDeg = std::atan2(dy, dx) * 57.2957795f;
        sf::RectangleShape seg({len, thickness});
        seg.setOrigin({0.f, thickness * 0.5f});
        seg.setPosition(a);
        seg.setRotation(sf::degrees(angleDeg));
        seg.setFillColor(color);
        target.draw(seg);
    }

    // Draws an organic meandering sage-green park polygon via modulated triangle fan
    void drawOrganicPark(sf::RenderTarget& target, float wx, float wy,
                         float radX, float radY, float seedPhase) const {
        const int segs = 28;
        sf::VertexArray fan(sf::PrimitiveType::TriangleFan, segs + 2);
        sf::Vector2f center = worldToScreen(wx, wy);
        fan[0].position = center;
        fan[0].color = sf::Color(156, 174, 134, 215);

        sf::VertexArray border(sf::PrimitiveType::LineStrip, segs + 1);
        for (int i = 0; i <= segs; i++) {
            float ang = (static_cast<float>(i) / static_cast<float>(segs)) * 6.2831853f;
            float mod = 1.f + 0.24f * std::sin(2.f * ang + seedPhase)
                            + 0.16f * std::cos(3.f * ang - seedPhase * 0.7f)
                            + 0.08f * std::sin(5.f * ang + seedPhase * 1.3f);
            float px = wx + std::cos(ang) * radX * mod;
            float py = wy + std::sin(ang) * radY * mod;
            sf::Vector2f sp = worldToScreen(px, py);
            fan[i + 1].position = sp;
            fan[i + 1].color = sf::Color(164, 180, 144, 200);
            border[i].position = sp;
            border[i].color = sf::Color(232, 224, 208, 135);
        }
        target.draw(fan);
        target.draw(border);
    }

    // Draws full-viewport tiled green parks, grid lines, streets, and blocks so no empty void appears
    void drawCartographicBackdrop(sf::RenderTarget& target) const {
        drawBox(target, 0.f, 0.f, MAP_W, WIN_H, sf::Color(222, 204, 180));

        float scale = baseScale * zoomLevel;
        if (scale < 0.05f) scale = 0.05f;
        float gridStep = 64.f * (0.65f + 0.35f * zoomLevel);
        if (gridStep < 28.f) gridStep = 28.f;
        if (gridStep > 140.f) gridStep = 140.f;

        float originX = std::fmod((MAP_W * 0.5f) + panX, gridStep);
        if (originX < 0.f) originX += gridStep;
        float originY = std::fmod((WIN_H * 0.5f) + panY, gridStep);
        if (originY < 0.f) originY += gridStep;

        for (float gx = originX; gx <= MAP_W; gx += gridStep) {
            drawSegment(target, {gx, 0.f}, {gx, WIN_H}, 1.f, sf::Color(196, 178, 152, 135));
        }
        for (float gy = originY; gy <= WIN_H; gy += gridStep) {
            drawSegment(target, {0.f, gy}, {MAP_W, gy}, 1.f, sf::Color(196, 178, 152, 135));
        }

        float cx = (mapMinX + mapMaxX) * 0.5f;
        float cy = (mapMinY + mapMaxY) * 0.5f;
        float spanX = (mapMaxX - mapMinX > 1.f) ? (mapMaxX - mapMinX) : 600.f;
        float spanY = (mapMaxY - mapMinY > 1.f) ? (mapMaxY - mapMinY) : 500.f;

        const float parks[9][5] = {
            {-0.46f, -0.44f, 0.17f, 0.11f, 0.4f},
            { 0.34f, -0.42f, 0.19f, 0.12f, 1.7f},
            {-0.16f, -0.10f, 0.10f, 0.06f, 2.8f},
            { 0.04f,  0.14f, 0.11f, 0.07f, 0.9f},
            { 0.46f,  0.18f, 0.18f, 0.13f, 2.2f},
            {-0.48f,  0.34f, 0.16f, 0.11f, 3.5f},
            { 0.16f,  0.44f, 0.14f, 0.09f, 1.1f},
            {-0.22f,  0.46f, 0.11f, 0.07f, 4.1f},
            { 0.52f, -0.10f, 0.12f, 0.09f, 2.5f}
        };

        const float streetCoords[10][4] = {
            {-0.75f, -0.32f,  0.75f, -0.26f},
            {-0.75f, -0.06f,  0.75f, -0.12f},
            {-0.75f,  0.20f,  0.75f,  0.15f},
            {-0.75f,  0.45f,  0.75f,  0.40f},
            {-0.38f, -0.70f, -0.32f,  0.70f},
            {-0.12f, -0.70f, -0.16f,  0.70f},
            { 0.14f, -0.70f,  0.18f,  0.70f},
            { 0.40f, -0.70f,  0.35f,  0.70f},
            {-0.55f, -0.52f,  0.32f,  0.54f},
            {-0.52f,  0.36f,  0.52f, -0.34f}
        };

        const float lots[14][4] = {
            {-0.33f, -0.24f, 0.055f, 0.038f},
            {-0.24f, -0.21f, 0.048f, 0.042f},
            {-0.06f, -0.24f, 0.060f, 0.036f},
            { 0.08f, -0.27f, 0.050f, 0.044f},
            { 0.24f, -0.21f, 0.058f, 0.040f},
            {-0.35f,  0.04f, 0.054f, 0.046f},
            {-0.22f,  0.10f, 0.045f, 0.035f},
            { 0.22f,  0.02f, 0.062f, 0.042f},
            { 0.30f,  0.09f, 0.046f, 0.038f},
            {-0.28f,  0.27f, 0.058f, 0.040f},
            {-0.08f,  0.28f, 0.052f, 0.044f},
            { 0.12f,  0.26f, 0.060f, 0.036f},
            { 0.26f,  0.30f, 0.050f, 0.042f},
            { 0.02f, -0.44f, 0.064f, 0.040f}
        };

        float tileW = spanX * 1.35f;
        float tileH = spanY * 1.35f;
        float minorW = 2.6f * (0.7f + 0.3f * zoomLevel);

        for (int tx = -1; tx <= 1; tx++) {
            for (int ty = -1; ty <= 1; ty++) {
                float offX = tx * tileW;
                float offY = ty * tileH;

                for (int i = 0; i < 9; i++) {
                    drawOrganicPark(target,
                                    cx + offX + parks[i][0] * spanX,
                                    cy + offY + parks[i][1] * spanY,
                                    parks[i][2] * spanX,
                                    parks[i][3] * spanY,
                                    parks[i][4] + static_cast<float>(tx + ty));
                }

                for (int i = 0; i < 10; i++) {
                    sf::Vector2f s1 = worldToScreen(cx + offX + streetCoords[i][0] * spanX,
                                                    cy + offY + streetCoords[i][1] * spanY);
                    sf::Vector2f s2 = worldToScreen(cx + offX + streetCoords[i][2] * spanX,
                                                    cy + offY + streetCoords[i][3] * spanY);
                    drawSegment(target, s1, s2, minorW, sf::Color(240, 232, 218, 175));
                }

                for (int i = 0; i < 14; i++) {
                    sf::Vector2f p = worldToScreen(cx + offX + lots[i][0] * spanX,
                                                   cy + offY + lots[i][1] * spanY);
                    float bw = lots[i][2] * spanX * scale;
                    float bh = lots[i][3] * spanY * scale;
                    drawBox(target, p.x - bw * 0.5f, p.y - bh * 0.5f, bw, bh, sf::Color(211, 192, 168, 155));
                }
            }
        }
    }

    // Draws all roads with dark navy casing, cyan active route glow, and km distance labels
    void drawRoads(sf::RenderTarget& target, const Graph& graph) const {
        int nodeCount = graph.getNodeCount();
        float zoomThick = 0.72f + 0.28f * zoomLevel;

        for (int i = 0; i < nodeCount; i++) {
            MapNode u;
            if (!graph.getNodeAt(i, u)) continue;
            sf::Vector2f pU = worldToScreen(u.x, u.y);

            RoadEdge* e = graph.getAdjacencyHead(i);
            while (e != nullptr) {
                if (u.id < e->toNodeId) {
                    MapNode v;
                    if (graph.getNodeById(e->toNodeId, v)) {
                        sf::Vector2f pV = worldToScreen(v.x, v.y);
                        drawSegment(target, pU, pV, 10.5f * zoomThick, sf::Color(240, 232, 218));
                        drawSegment(target, pU, pV, 6.8f * zoomThick, sf::Color(44, 62, 80));
                    }
                }
                e = e->next;
            }
        }

        for (int i = 0; i < nodeCount; i++) {
            MapNode u;
            if (!graph.getNodeAt(i, u)) continue;
            sf::Vector2f pU = worldToScreen(u.x, u.y);

            RoadEdge* e = graph.getAdjacencyHead(i);
            while (e != nullptr) {
                if (u.id < e->toNodeId && e->isHighlighted) {
                    MapNode v;
                    if (graph.getNodeById(e->toNodeId, v)) {
                        sf::Vector2f pV = worldToScreen(v.x, v.y);
                        float pulse = 0.65f + 0.35f * std::sin(beaconPulse * 1.8f);
                        std::uint8_t glowA = static_cast<std::uint8_t>(100.f * pulse);
                        drawSegment(target, pU, pV, 14.5f * zoomThick, sf::Color(0, 212, 240, glowA));
                        drawSegment(target, pU, pV, 5.8f * zoomThick, sf::Color(22, 204, 232));
                    }
                }
                e = e->next;
            }
        }

        for (int i = 0; i < nodeCount; i++) {
            MapNode u;
            if (!graph.getNodeAt(i, u)) continue;
            sf::Vector2f pU = worldToScreen(u.x, u.y);

            RoadEdge* e = graph.getAdjacencyHead(i);
            while (e != nullptr) {
                if (u.id < e->toNodeId) {
                    MapNode v;
                    if (graph.getNodeById(e->toNodeId, v)) {
                        sf::Vector2f pV = worldToScreen(v.x, v.y);
                        float dx = pV.x - pU.x;
                        float dy = pV.y - pU.y;
                        float len = std::sqrt(dx * dx + dy * dy);
                        if (len > 36.f && fontLoaded) {
                            float angleDeg = std::atan2(dy, dx) * 57.2957795f;
                            if (angleDeg > 90.f) angleDeg -= 180.f;
                            if (angleDeg < -90.f) angleDeg += 180.f;

                            float nx = -dy / len;
                            float ny = dx / len;
                            if (ny > 0.f) { nx = -nx; ny = -ny; }

                            sf::Vector2f mid = {(pU.x + pV.x) * 0.5f + nx * 11.f,
                                                (pU.y + pV.y) * 0.5f + ny * 11.f};

                            char label[24];
                            std::snprintf(label, sizeof(label), "%.1f km", e->weight);
                            sf::Text txt(font, label, 10);
                            txt.setFillColor(sf::Color(50, 56, 64));
                            txt.setOutlineColor(sf::Color(236, 226, 208, 220));
                            txt.setOutlineThickness(2.f);
                            sf::FloatRect b = txt.getLocalBounds();
                            txt.setOrigin({b.position.x + b.size.x * 0.5f, b.position.y + b.size.y * 0.5f});
                            txt.setPosition(mid);
                            txt.setRotation(sf::degrees(angleDeg));
                            target.draw(txt);
                        }
                    }
                }
                e = e->next;
            }
        }
    }

    // Draws grey intersection nodes with junction labels, and teal hospital badges with ICU bed counts
    void drawNodesAndHospitals(sf::RenderTarget& target, SimulationEngine& sim) const {
        Graph& graph = sim.getGraph();
        AVLTree& tree = sim.getHospitalTree();

        Hospital hospitals[64];
        int hospCount = tree.getAllSorted(hospitals, 64);

        Hospital activeTarget = sim.getTargetHospital();
        bool hasActive = sim.isDispatchActive();
        int nodeCount = graph.getNodeCount();

        for (int i = 0; i < nodeCount; i++) {
            MapNode node;
            if (!graph.getNodeAt(i, node) || node.isHospital) continue;
            sf::Vector2f pos = worldToScreen(node.x, node.y);

            float r = 9.5f;
            sf::CircleShape circle(r, 24);
            circle.setOrigin({r, r});
            circle.setPosition(pos);
            circle.setFillColor(sf::Color(178, 182, 186));
            circle.setOutlineColor(sf::Color(92, 100, 108));
            circle.setOutlineThickness(1.8f);
            target.draw(circle);

            if (node.name[0] != '\0') {
                drawText(target, node.name, pos.x, pos.y + 18.f, 11, sf::Color(36, 42, 50), true, true);
            }
        }

        for (int i = 0; i < nodeCount; i++) {
            MapNode node;
            if (!graph.getNodeAt(i, node) || !node.isHospital) continue;
            sf::Vector2f pos = worldToScreen(node.x, node.y);

            Hospital h;
            bool foundH = false;
            for (int j = 0; j < hospCount; j++) {
                if (hospitals[j].id == node.hospitalId || hospitals[j].nodeId == node.id) {
                    h = hospitals[j];
                    foundH = true;
                    break;
                }
            }
            if (!foundH) {
                copyText(h.name, 48, node.name);
                h.availableIcuBeds = 0;
            }

            bool isTarget = (hasActive && (h.id == activeTarget.id || node.id == activeTarget.nodeId));

            sf::CircleShape haloOuter(24.f, 32);
            haloOuter.setOrigin({24.f, 24.f});
            haloOuter.setPosition(pos);
            haloOuter.setFillColor(isTarget ? sf::Color(22, 200, 224, 65) : sf::Color(44, 152, 150, 46));
            target.draw(haloOuter);

            sf::CircleShape haloInner(18.f, 32);
            haloInner.setOrigin({18.f, 18.f});
            haloInner.setPosition(pos);
            haloInner.setFillColor(sf::Color(44, 152, 150, 88));
            target.draw(haloInner);

            sf::CircleShape badge(13.f, 32);
            badge.setOrigin({13.f, 13.f});
            badge.setPosition(pos);
            badge.setFillColor(sf::Color(42, 144, 142));
            badge.setOutlineColor(sf::Color(250, 250, 248, 235));
            badge.setOutlineThickness(1.8f);
            target.draw(badge);

            drawBox(target, pos.x - 1.8f, pos.y - 6.f, 3.6f, 12.f, sf::Color::White);
            drawBox(target, pos.x - 6.f, pos.y - 1.8f, 12.f, 3.6f, sf::Color::White);

            char line1[64];
            char line2[48];
            std::snprintf(line1, sizeof(line1), "%s", h.name);
            std::snprintf(line2, sizeof(line2), "(ICU Beds: %02d)", h.availableIcuBeds);

            float textW = 80.f;
            if (fontLoaded) {
                sf::Text t1(font, line1, 10);
                sf::Text t2(font, line2, 9);
                float w1 = t1.getLocalBounds().size.x;
                float w2 = t2.getLocalBounds().size.x;
                textW = (w1 > w2) ? w1 : w2;
            }
            float cardW = textW + 12.f;
            float cardH = 27.f;
            float cardX = pos.x - cardW * 0.5f;
            float cardY = pos.y + 15.f;

            sf::Color pillFill(242, 240, 236, 195);
            sf::Color pillBorder = isTarget ? sf::Color(22, 196, 224, 210) : sf::Color(196, 192, 184, 135);
            drawBox(target, cardX, cardY, cardW, cardH, pillFill, pillBorder, isTarget ? 1.5f : 0.8f);

            drawText(target, line1, cardX + cardW * 0.5f, cardY + 8.f, 10, sf::Color(44, 50, 58), true, true);
            sf::Color bedCol = (h.availableIcuBeds > 0) ? sf::Color(58, 86, 86) : sf::Color(196, 42, 42);
            drawText(target, line2, cardX + cardW * 0.5f, cardY + 19.f, 9, bedCol, false, true);
        }
    }

    // Draws pulsing red beacon at emergency origin and green confirmation beacon upon hospital arrival
    void drawTargetBeacon(sf::RenderTarget& target, SimulationEngine& sim) const {
        Graph& graph = sim.getGraph();
        int beaconNodeId = -1;
        bool isGreenArrival = false;

        if (sim.isDispatchActive()) {
            if (arrivedAtHospital) {
                Hospital h = sim.getTargetHospital();
                beaconNodeId = h.nodeId;
                isGreenArrival = true;
            } else {
                Patient p = sim.getCurrentPatient();
                beaconNodeId = p.locationNodeId;
                isGreenArrival = false;
            }
        } else {
            Patient topP;
            if (getHighestPriorityPatient(sim, topP)) {
                beaconNodeId = topP.locationNodeId;
            }
        }

        if (beaconNodeId == -1) return;

        MapNode bNode;
        if (!graph.getNodeById(beaconNodeId, bNode)) return;
        sf::Vector2f pos = worldToScreen(bNode.x, bNode.y);

        sf::Color baseRgb = isGreenArrival ? sf::Color(46, 160, 67) : sf::Color(226, 36, 36);

        for (int k = 0; k < 2; k++) {
            float phase = std::fmod(beaconPulse * 0.45f + k * 0.5f, 1.f);
            float rad = 17.f + phase * 30.f;
            std::uint8_t alpha = static_cast<std::uint8_t>((1.f - phase) * 145.f);

            sf::CircleShape ring(rad, 36);
            ring.setOrigin({rad, rad});
            ring.setPosition(pos);
            ring.setFillColor(sf::Color(baseRgb.r, baseRgb.g, baseRgb.b, alpha / 3));
            ring.setOutlineColor(sf::Color(baseRgb.r, baseRgb.g, baseRgb.b, alpha));
            ring.setOutlineThickness(2.f);
            target.draw(ring);
        }

        float coreR = isGreenArrival ? 16.f : 13.f;
        sf::CircleShape core(coreR, 32);
        core.setOrigin({coreR, coreR});
        core.setPosition(pos);
        core.setFillColor(baseRgb);
        core.setOutlineColor(sf::Color(255, 255, 255, 220));
        core.setOutlineThickness(2.f);
        target.draw(core);

        if (isGreenArrival) {
            sf::Vector2f p1(pos.x - 5.5f, pos.y + 0.5f);
            sf::Vector2f p2(pos.x - 1.5f, pos.y + 4.5f);
            sf::Vector2f p3(pos.x + 6.5f, pos.y - 4.f);
            drawSegment(target, p1, p2, 2.8f, sf::Color::White);
            drawSegment(target, p2, p3, 2.8f, sf::Color::White);
            drawText(target, "Arrival Confirmed", pos.x, pos.y - 28.f, 11, sf::Color(24, 96, 38), true, true);
        } else {
            drawText(target, "EMERGENCY", pos.x, pos.y - 26.f, 10, sf::Color(186, 24, 24), true, true);
        }
    }

    // Draws angled white ambulance van with red cross, flashing light bar, and speed/ETA badge
    void drawAmbulance(sf::RenderTarget& target, const SimulationEngine& sim) const {
        if (!sim.isDispatchActive()) return;

        sf::Vector2f pos = worldToScreen(ambulanceX, ambulanceY);
        float drawAngle = ambulanceAngleDeg;
        bool flipX = false;
        if (drawAngle > 90.f || drawAngle < -90.f) {
            flipX = true;
            drawAngle += 180.f;
            if (drawAngle > 180.f) drawAngle -= 360.f;
        }

        sf::Transform xform;
        xform.translate(pos);
        xform.rotate(sf::degrees(drawAngle));
        if (flipX) xform.scale({-1.f, 1.f});
        sf::RenderStates states;
        states.transform = xform;

        sf::RectangleShape shadow({44.f, 9.f});
        shadow.setOrigin({22.f, -8.f});
        shadow.setFillColor(sf::Color(0, 0, 0, 52));
        target.draw(shadow, states);

        sf::RectangleShape body({28.f, 18.f});
        body.setOrigin({19.f, 10.5f});
        body.setFillColor(sf::Color(252, 253, 255));
        body.setOutlineColor(sf::Color(70, 82, 95));
        body.setOutlineThickness(1.4f);
        target.draw(body, states);

        sf::ConvexShape cab(4);
        cab.setPoint(0, {9.f, -8.5f});
        cab.setPoint(1, {16.f, -8.5f});
        cab.setPoint(2, {21.f, 0.f});
        cab.setPoint(3, {9.f, 7.5f});
        cab.setFillColor(sf::Color(242, 245, 249));
        cab.setOutlineColor(sf::Color(70, 82, 95));
        cab.setOutlineThickness(1.4f);
        target.draw(cab, states);

        sf::ConvexShape glass(4);
        glass.setPoint(0, {10.5f, -6.5f});
        glass.setPoint(1, {15.f, -6.5f});
        glass.setPoint(2, {18.5f, -1.f});
        glass.setPoint(3, {10.5f, -1.f});
        glass.setFillColor(sf::Color(92, 165, 212));
        target.draw(glass, states);

        sf::RectangleShape stripe({26.f, 2.8f});
        stripe.setOrigin({18.f, -2.f});
        stripe.setFillColor(sf::Color(220, 38, 38));
        target.draw(stripe, states);

        sf::RectangleShape crossV({2.8f, 8.5f});
        crossV.setOrigin({7.f, 7.5f});
        crossV.setFillColor(sf::Color(220, 38, 38));
        target.draw(crossV, states);

        sf::RectangleShape crossH({8.5f, 2.8f});
        crossH.setOrigin({9.8f, 4.7f});
        crossH.setFillColor(sf::Color(220, 38, 38));
        target.draw(crossH, states);

        for (int w = 0; w < 2; w++) {
            float wx = (w == 0) ? -11.f : 12.5f;
            sf::CircleShape tire(4.f, 16);
            tire.setOrigin({4.f, 4.f});
            tire.setPosition({wx, 8.f});
            tire.setFillColor(sf::Color(38, 44, 52));
            target.draw(tire, states);
        }

        bool flashRed = (static_cast<int>(sirenTimer * 7.f) % 2 == 0);
        sf::RectangleShape lightBar({7.5f, 3.2f});
        lightBar.setOrigin({2.f, 13.8f});
        lightBar.setFillColor(flashRed ? sf::Color(245, 40, 40) : sf::Color(42, 118, 255));
        target.draw(lightBar, states);

        sf::CircleShape sirenGlow(8.5f, 20);
        sirenGlow.setOrigin({8.5f, 8.5f});
        sirenGlow.setPosition({2.f, -12.5f});
        sirenGlow.setFillColor(flashRed ? sf::Color(255, 50, 50, 95) : sf::Color(50, 130, 255, 95));
        target.draw(sirenGlow, states);

        float remKm = totalRouteKm * (1.f - ambulanceProgress);
        if (remKm < 0.f) remKm = 0.f;
        int etaSecs = arrivedAtHospital ? 0 : static_cast<int>(remKm / 0.02f);

        char badgeTxt[48];
        if (arrivedAtHospital) {
            std::snprintf(badgeTxt, sizeof(badgeTxt), "0 km/h | ETA 00:00");
        } else {
            std::snprintf(badgeTxt, sizeof(badgeTxt), "%.0f km/h | ETA %02d:%02d",
                          ambulanceSpeedKmh, etaSecs / 60, etaSecs % 60);
        }

        drawBox(target, pos.x - 54.f, pos.y - 40.f, 108.f, 18.f,
                sf::Color(26, 36, 48, 218), sf::Color(22, 204, 232), 1.f);
        drawText(target, badgeTxt, pos.x, pos.y - 31.f, 10, sf::Color::White, true, true);
    }

    // Draws top-left zoom / auto-track buttons and bottom-right scale bar over the map
    void drawMapHud(sf::RenderTarget& target) const {
        bool hovIn = btnZoomInRect.contains({hoverMouseX, hoverMouseY});
        bool hovOut = btnZoomOutRect.contains({hoverMouseX, hoverMouseY});
        bool hovAuto = btnAutoCamRect.contains({hoverMouseX, hoverMouseY});

        drawBox(target, btnZoomInRect.position.x + 1.f, btnZoomInRect.position.y + 1.f,
                btnZoomInRect.size.x, btnZoomInRect.size.y, sf::Color(0, 0, 0, 28));
        drawBox(target, btnZoomInRect.position.x, btnZoomInRect.position.y,
                btnZoomInRect.size.x, btnZoomInRect.size.y,
                hovIn ? sf::Color(242, 245, 248) : sf::Color(252, 251, 249, 238),
                sf::Color(190, 186, 178), 1.f);
        drawText(target, "+", btnZoomInRect.position.x + 16.f, btnZoomInRect.position.y + 15.f,
                 18, sf::Color(48, 54, 62), true, true);

        drawBox(target, btnZoomOutRect.position.x + 1.f, btnZoomOutRect.position.y + 1.f,
                btnZoomOutRect.size.x, btnZoomOutRect.size.y, sf::Color(0, 0, 0, 28));
        drawBox(target, btnZoomOutRect.position.x, btnZoomOutRect.position.y,
                btnZoomOutRect.size.x, btnZoomOutRect.size.y,
                hovOut ? sf::Color(242, 245, 248) : sf::Color(252, 251, 249, 238),
                sf::Color(190, 186, 178), 1.f);
        drawText(target, "-", btnZoomOutRect.position.x + 16.f, btnZoomOutRect.position.y + 14.f,
                 18, sf::Color(48, 54, 62), true, true);

        drawBox(target, btnAutoCamRect.position.x + 1.f, btnZoomOutRect.position.y + 37.f,
                btnAutoCamRect.size.x, btnAutoCamRect.size.y, sf::Color(0, 0, 0, 28));
        drawBox(target, btnAutoCamRect.position.x, btnAutoCamRect.position.y,
                btnAutoCamRect.size.x, btnAutoCamRect.size.y,
                hovAuto ? sf::Color(235, 245, 245) : (!manualCamera ? sf::Color(232, 248, 248, 242) : sf::Color(252, 251, 249, 238)),
                !manualCamera ? sf::Color(42, 144, 142) : sf::Color(190, 186, 178), 1.f);
        drawText(target, "A", btnAutoCamRect.position.x + 16.f, btnAutoCamRect.position.y + 15.f,
                 13, !manualCamera ? sf::Color(32, 120, 118) : sf::Color(68, 74, 82), true, true);

        const char* sirenLabel = (sirenSound == nullptr) ? "Siren: no audio"
                               : (sirenMuted ? "Siren [M]: MUTED" : "Siren [M]: ON");
        // Key hints sit in a small translucent box at the bottom-left so they never cover map labels
        float hintTop = WIN_H - 112.f;
        drawBox(target, 10.f, hintTop - 6.f, 176.f, 108.f, sf::Color(246, 242, 234, 215));
        drawText(target, "[E] New emergency", 18.f, hintTop + 4.f, 11, sf::Color(55, 62, 70), false, false);
        drawText(target, "[X] Mass casualty", 18.f, hintTop + 22.f, 11, sf::Color(55, 62, 70), false, false);
        drawText(target, "[F] Find patient by ID", 18.f, hintTop + 40.f, 11, sf::Color(55, 62, 70), false, false);
        drawText(target, "[H] Treated patients", 18.f, hintTop + 58.f, 11, sf::Color(55, 62, 70), false, false);
        drawText(target, sirenLabel, 18.f, hintTop + 76.f, 11, sf::Color(55, 62, 70), false, false);

        float sbX = MAP_W - 196.f;
        float sbY = WIN_H - 36.f;
        drawBox(target, sbX, sbY, 182.f, 24.f, sf::Color(250, 249, 246, 230), sf::Color(195, 190, 182), 1.f);
        drawText(target, "500m", sbX + 8.f, sbY + 5.f, 10, sf::Color(55, 62, 70), false, false);
        drawBox(target, sbX + 42.f, sbY + 9.f, 76.f, 5.f, sf::Color(235, 233, 228), sf::Color(90, 96, 104), 1.f);
        float fillW = 26.f * zoomLevel;
        if (fillW < 10.f) fillW = 10.f;
        if (fillW > 74.f) fillW = 74.f;
        drawBox(target, sbX + 42.f, sbY + 9.f, fillW, 5.f, sf::Color(70, 76, 84));
        drawText(target, "More 20m", sbX + 124.f, sbY + 5.f, 10, sf::Color(55, 62, 70), false, false);
    }

    // Writes the place name of a map node (falls back to "Node #id" if unnamed)
    void getNodeLabel(SimulationEngine& sim, int nodeId, char* out, int maxLen) const {
        MapNode mn;
        if (sim.getGraph().getNodeById(nodeId, mn) && mn.name[0] != '\0') {
            copyText(out, maxLen, mn.name);
        } else {
            std::snprintf(out, maxLen, "Node #%d", nodeId);
        }
    }

    // Draws a short-lived banner at the top of the map when a new emergency arrives
    void drawToast(sf::RenderTarget& target) const {
        if (toastTimer <= 0.f) return;
        float fade = (toastTimer < 0.5f) ? (toastTimer / 0.5f) : 1.f;
        std::uint8_t a = static_cast<std::uint8_t>(235.f * fade);
        sf::Color fill = (toastSeverity >= 8) ? sf::Color(214, 42, 42, a)
                       : ((toastSeverity >= 5) ? sf::Color(232, 140, 40, a) : sf::Color(58, 134, 198, a));
        float w = 420.f;
        float h = 36.f;
        float x = (MAP_W - w) * 0.5f;
        float y = 14.f;
        drawBox(target, x, y, w, h, fill);
        drawText(target, toastText, x + w * 0.5f, y + h * 0.5f, 13, sf::Color(255, 255, 255, a), true, true);
    }

    // Draws the 'recently treated' panel: newest patient first, read backwards from the history list tail
    void drawHistoryPanel(sf::RenderTarget& target, SimulationEngine& sim) {
        if (!showHistory) return;
        char lines[5][96];
        int n = sim.getRecentTreated(lines, 5);
        float w = 500.f;
        float h = 40.f + 22.f * 5.f;
        float x = (MAP_W - w) * 0.5f;
        float y = 62.f;
        drawBox(target, x, y, w, h, sf::Color(250, 247, 240, 238));
        drawText(target, "Recently treated (newest first)    [H] close", x + 14.f, y + 8.f, 13,
                 sf::Color(32, 56, 72), true, false);
        if (n == 0) {
            drawText(target, "No patients treated yet", x + 14.f, y + 38.f, 12, sf::Color(90, 96, 104), false, false);
        }
        for (int i = 0; i < n; i++) {
            drawText(target, lines[i], x + 14.f, y + 36.f + 22.f * static_cast<float>(i), 12,
                     sf::Color(40, 46, 54), false, false);
        }
    }

    // Draws the patient-ID search box at the top of the map while search mode is on
    void drawSearchBar(sf::RenderTarget& target) const {
        if (!searchMode) return;
        float w = 480.f;
        float h = 38.f;
        float x = (MAP_W - w) * 0.5f;
        float y = 14.f;
        drawBox(target, x, y, w, h, sf::Color(32, 56, 72, 240));
        char line[96];
        std::snprintf(line, sizeof(line), "Find patient ID: %s_    [Enter] search   [F] cancel", searchBuf);
        drawText(target, line, x + w * 0.5f, y + h * 0.5f, 13, sf::Color(255, 255, 255), true, true);
    }

    // Looks the typed ID up in the engine's hash table and shows the result as a banner and log line
    void runPatientSearch(SimulationEngine& sim, int id) {
        char info[128];
        char msg[96];
        if (sim.describePatient(id, info, sizeof(info))) {
            Patient found;
            toastSeverity = sim.findPatientById(id, found) ? found.severity : 4;
            std::snprintf(toastText, sizeof(toastText), "%s", info);
            std::snprintf(msg, sizeof(msg), "%s", info);
        } else {
            toastSeverity = 4;
            std::snprintf(toastText, sizeof(toastText), "Patient #%d not found", id);
            std::snprintf(msg, sizeof(msg), "Patient #%d not found", id);
        }
        toastTimer = TOAST_DURATION + 2.f;
        addLog(msg);
    }

    // Handles typed characters while search mode is active (digits, backspace, enter)
    void handleSearchText(std::uint32_t ch, SimulationEngine& sim) {
        if (!searchMode) return;
        if (ch >= '0' && ch <= '9') {
            if (searchLen < 6) {
                searchBuf[searchLen++] = static_cast<char>(ch);
                searchBuf[searchLen] = '\0';
            }
        } else if (ch == 8u || ch == 127u) {
            if (searchLen > 0) {
                searchLen--;
                searchBuf[searchLen] = '\0';
            }
        } else if (ch == 13u || ch == 10u) {
            if (searchLen > 0) {
                int id = 0;
                for (int i = 0; i < searchLen; i++) {
                    id = id * 10 + (searchBuf[i] - '0');
                }
                runPatientSearch(sim, id);
            }
            searchMode = false;
        }
    }

    // Draws the right sidebar: Dispatch/Complete buttons, Triage Queue, Symptom Triggers, and Status Log
    void drawSidebar(sf::RenderTarget& target, SimulationEngine& sim) const {
        drawBox(target, SIDEBAR_X, 0.f, SIDEBAR_W, WIN_H, sf::Color(243, 241, 237));
        drawBox(target, SIDEBAR_X, 0.f, 1.5f, WIN_H, sf::Color(208, 204, 196));

        bool hasDispatch = sim.isDispatchActive();
        bool hasQueue = !sim.getTriageQueue().isEmpty();

        bool canDispatch = !hasDispatch && hasQueue;
        bool hovDisp = btnDispatchRect.contains({hoverMouseX, hoverMouseY});
        sf::Color dispCol = canDispatch
            ? (hovDisp ? sf::Color(22, 114, 98) : sf::Color(30, 136, 117))
            : sf::Color(175, 180, 184);
        drawBox(target, btnDispatchRect.position.x, btnDispatchRect.position.y,
                btnDispatchRect.size.x, btnDispatchRect.size.y, dispCol, sf::Color(20, 95, 82), canDispatch ? 1.f : 0.f);
        drawText(target, "Dispatch Next [D]",
                 btnDispatchRect.position.x + btnDispatchRect.size.x * 0.5f,
                 btnDispatchRect.position.y + btnDispatchRect.size.y * 0.5f,
                 13, sf::Color::White, true, true);

        bool hovComp = btnCompleteRect.contains({hoverMouseX, hoverMouseY});
        sf::Color compCol = hasDispatch
            ? (hovComp ? sf::Color(36, 126, 62) : sf::Color(44, 148, 74))
            : sf::Color(175, 180, 184);
        drawBox(target, btnCompleteRect.position.x, btnCompleteRect.position.y,
                btnCompleteRect.size.x, btnCompleteRect.size.y, compCol, sf::Color(30, 108, 52), hasDispatch ? 1.f : 0.f);
        drawText(target, "Complete [C]",
                 btnCompleteRect.position.x + btnCompleteRect.size.x * 0.5f,
                 btnCompleteRect.position.y + btnCompleteRect.size.y * 0.5f,
                 13, sf::Color::White, true, true);

        float cardX = SIDEBAR_X + 14.f;
        float cardW = SIDEBAR_W - 28.f;
        float qY = 64.f;
        float qH = 268.f;
        drawBox(target, cardX, qY, cardW, qH, sf::Color(250, 249, 246), sf::Color(210, 206, 198), 1.f);
        drawText(target, "Priority Triage Queue", cardX + 12.f, qY + 10.f, 15, sf::Color(42, 48, 56), true, false);
        drawBox(target, cardX + 10.f, qY + 34.f, cardW - 20.f, 1.f, sf::Color(226, 222, 214));

        {
            char qCount[48];
            int waiting = sim.getTriageQueue().getSize();
            bool massNext = sim.nextDispatchIsMassCasualty();
            if (massNext) {
                std::snprintf(qCount, sizeof(qCount), "%d waiting | MASS MODE", waiting);
            } else {
                std::snprintf(qCount, sizeof(qCount), "%d waiting", waiting);
            }
            drawText(target, qCount, cardX + cardW - 96.f, qY + 19.f, 12,
                     massNext ? sf::Color(200, 36, 36) : sf::Color(110, 116, 124), massNext, true);
        }

        Patient snap[MAX_SNAPSHOT];
        int snapCount = sim.getTriageQueue().getSnapshot(snap, MAX_SNAPSHOT);
        for (int i = 1; i < snapCount; i++) {
            Patient key = snap[i];
            int j = i - 1;
            while (j >= 0 && (snap[j].severity < key.severity ||
                          (snap[j].severity == key.severity && snap[j].arrivalOrder > key.arrivalOrder))) {
                snap[j + 1] = snap[j];
                j--;
            }
            snap[j + 1] = key;
        }

        float itemY = qY + 44.f;
        const float itemH = 62.f;
        int slotsShown = 0;

        if (hasDispatch && slotsShown < 3) {
            Patient cur = sim.getCurrentPatient();
            Hospital tgt = sim.getTargetHospital();
            sf::Color fillCol = arrivedAtHospital ? sf::Color(42, 164, 70)
                                                  : ((cur.severity >= 8) ? sf::Color(214, 42, 42) : sf::Color(242, 152, 54));
            sf::Color accentCol = arrivedAtHospital ? sf::Color(28, 126, 52)
                                                    : ((cur.severity >= 8) ? sf::Color(168, 24, 24) : sf::Color(204, 114, 24));

            drawBox(target, cardX + 12.f, itemY, cardW - 24.f, itemH, fillCol);
            drawBox(target, cardX + 12.f, itemY, 5.f, itemH, accentCol);

            const char* tier = (cur.severity >= 8) ? "CRITICAL" : ((cur.severity >= 5) ? "URGENT" : "STABLE");
            char l1[72];
            std::snprintf(l1, sizeof(l1), "%s - Severity: %d (%s)", tier, cur.severity, cur.symptom);
            drawText(target, l1, cardX + 24.f, itemY + 8.f, 12, sf::Color::White, true, false);

            float remKm = totalRouteKm * (1.f - ambulanceProgress);
            if (remKm < 0.f) remKm = 0.f;
            int etaSecs = arrivedAtHospital ? 0 : static_cast<int>(remKm / 0.02f);
            char l2[64];
            std::snprintf(l2, sizeof(l2), "-> %s | ETA: %02d:%02d",
                          tgt.name, etaSecs / 60, etaSecs % 60);
            drawText(target, l2, cardX + 24.f, itemY + 32.f, 11, sf::Color(245, 250, 245), false, false);

            const char* statusTag = arrivedAtHospital ? "Admitted" : "En Route";
            drawBox(target, cardX + cardW - 84.f, itemY + 29.f, 64.f, 20.f, sf::Color(255, 255, 255, 225));
            drawText(target, statusTag, cardX + cardW - 52.f, itemY + 39.f, 10, accentCol, true, true);

            itemY += itemH + 6.f;
            slotsShown++;
        }

        for (int i = 0; i < snapCount && slotsShown < 3; i++) {
            const Patient& p = snap[i];
            bool isCrit = (p.severity >= 8);
            bool isUrg = (p.severity >= 5 && p.severity < 8);
            sf::Color fillCol = isCrit ? sf::Color(214, 42, 42)
                                       : (isUrg ? sf::Color(244, 158, 66) : sf::Color(58, 134, 198));
            sf::Color accentCol = isCrit ? sf::Color(166, 26, 26)
                                         : (isUrg ? sf::Color(204, 118, 28) : sf::Color(36, 98, 152));
            sf::Color txtCol = isUrg ? sf::Color(44, 34, 24) : sf::Color::White;

            drawBox(target, cardX + 12.f, itemY, cardW - 24.f, itemH, fillCol);
            drawBox(target, cardX + 12.f, itemY, 5.f, itemH, accentCol);

            const char* tier = isCrit ? "CRITICAL" : (isUrg ? "URGENT" : "STABLE");
            char l1[72];
            std::snprintf(l1, sizeof(l1), "%s - Severity: %d (%s)", tier, p.severity, p.symptom);
            drawText(target, l1, cardX + 24.f, itemY + 8.f, 12, txtCol, true, false);

            char placeName[48];
            getNodeLabel(sim, p.locationNodeId, placeName, sizeof(placeName));
            char l2[112];
            std::snprintf(l2, sizeof(l2), "#%d %s | Age %d | %s | %s",
                          p.id, p.name, p.age, p.bloodGroup, placeName);
            drawText(target, l2, cardX + 24.f, itemY + 32.f, 11, txtCol, false, false);

            bool tieWithNext = (i + 1 < snapCount && snap[i + 1].severity == p.severity);
            bool tieWithPrev = (i > 0 && snap[i - 1].severity == p.severity);
            char l3[96];
            if (tieWithPrev) {
                std::snprintf(l3, sizeof(l3), "Arrival #%d | Waits: same severity, came later", p.arrivalOrder + 1);
            } else if (tieWithNext) {
                std::snprintf(l3, sizeof(l3), "Arrival #%d | Wins tie: same severity, came first", p.arrivalOrder + 1);
            } else if (i == 0) {
                std::snprintf(l3, sizeof(l3), "Arrival #%d | Highest severity, served first", p.arrivalOrder + 1);
            } else {
                std::snprintf(l3, sizeof(l3), "Arrival #%d | Waiting in queue", p.arrivalOrder + 1);
            }
            drawText(target, l3, cardX + 24.f, itemY + 46.f, 10, txtCol, false, false);

            itemY += itemH + 6.f;
            slotsShown++;
        }

        if (slotsShown == 0) {
            drawText(target, "No waiting patients in triage queue.",
                     cardX + cardW * 0.5f, qY + 135.f, 12, sf::Color(125, 130, 136), false, true);
        }

        drawText(target, "Red 8-10 Critical  |  Orange 5-7 Urgent  |  Blue 1-4 Stable",
                 cardX + 14.f, qY + qH - 20.f, 10, sf::Color(110, 116, 124), false, false);

        float sY = 336.f;
        float sH = 194.f;
        drawBox(target, cardX, sY, cardW, sH, sf::Color(250, 249, 246), sf::Color(210, 206, 198), 1.f);
        drawText(target, "Symptom Trigger Panel", cardX + 12.f, sY + 10.f, 15, sf::Color(42, 48, 56), true, false);
        drawBox(target, cardX + 10.f, sY + 34.f, cardW - 20.f, 1.f, sf::Color(226, 222, 214));

        const char* symLabels[3] = {
            "Acute Chest Pain",
            "Hypoxia Detected",
            "ECG Abnormality"
        };
        for (int i = 0; i < 3; i++) {
            const sf::FloatRect& r = symptomRowRects[i];
            bool hov = r.contains({hoverMouseX, hoverMouseY});
            drawBox(target, r.position.x, r.position.y, r.size.x, r.size.y,
                    hov ? sf::Color(246, 236, 236) : sf::Color(253, 252, 250),
                    hov ? sf::Color(214, 72, 72) : sf::Color(228, 224, 216), 1.f);

            float ix = r.position.x + 10.f;
            float iy = r.position.y + 8.f;
            drawBox(target, ix, iy, 24.f, 24.f, sf::Color(210, 42, 42));
            sf::Vector2f w0(ix + 3.f, iy + 12.f);
            sf::Vector2f w1(ix + 7.f, iy + 12.f);
            sf::Vector2f w2(ix + 10.f, iy + 5.f);
            sf::Vector2f w3(ix + 14.f, iy + 19.f);
            sf::Vector2f w4(ix + 17.f, iy + 12.f);
            sf::Vector2f w5(ix + 21.f, iy + 12.f);
            drawSegment(target, w0, w1, 1.8f, sf::Color::White);
            drawSegment(target, w1, w2, 1.8f, sf::Color::White);
            drawSegment(target, w2, w3, 1.8f, sf::Color::White);
            drawSegment(target, w3, w4, 1.8f, sf::Color::White);
            drawSegment(target, w4, w5, 1.8f, sf::Color::White);

            drawText(target, symLabels[i], ix + 34.f, r.position.y + 12.f, 13, sf::Color(48, 54, 62), false, false);
        }

        float lY = 542.f;
        float lH = 204.f;
        drawBox(target, cardX, lY, cardW, lH, sf::Color(250, 249, 246), sf::Color(210, 206, 198), 1.f);
        drawText(target, "Live Status Log", cardX + 12.f, lY + 10.f, 15, sf::Color(42, 48, 56), true, false);
        drawBox(target, cardX + 10.f, lY + 34.f, cardW - 20.f, 1.f, sf::Color(226, 222, 214));

        int maxVisible = 7;
        int startIdx = (logCount > maxVisible) ? (logCount - maxVisible) : 0;
        float lineY = lY + 44.f;
        for (int i = startIdx; i < logCount; i++) {
            drawText(target, logLines[i], cardX + 14.f, lineY, 11, sf::Color(58, 64, 72), false, false);
            lineY += 20.f;
        }

        drawBox(target, cardX + 14.f, lY + lH - 12.f, cardW - 28.f, 4.f, sf::Color(226, 224, 218));
        drawBox(target, cardX + 14.f, lY + lH - 12.f, 140.f, 4.f, sf::Color(178, 176, 170));
    }

    // Moves ambulance forward along activeRoute from emergency scene (0) to target hospital (n-1)
    void updateAmbulanceKinematics(SimulationEngine& sim) {
        DoublyLinkedList& route = sim.getActiveRoute();
        Graph& graph = sim.getGraph();
        int n = route.size();

        if (n <= 0) return;
        if (n == 1) {
            MapNode only;
            if (graph.getNodeById(route.getAt(0), only)) {
                ambulanceX = only.x;
                ambulanceY = only.y;
                ambulanceAngleDeg = 0.f;
            }
            arrivedAtHospital = true;
            return;
        }

        MapNode pts[128];
        int count = 0;
        for (int i = 0; i < n && count < 128; i++) {
            MapNode node;
            if (graph.getNodeById(route.getAt(i), node)) {
                pts[count++] = node;
            }
        }
        if (count < 2) return;

        float segLens[127];
        float totalWorld = 0.f;
        for (int i = 0; i < count - 1; i++) {
            float dx = pts[i + 1].x - pts[i].x;
            float dy = pts[i + 1].y - pts[i].y;
            segLens[i] = std::sqrt(dx * dx + dy * dy);
            totalWorld += segLens[i];
        }
        if (totalWorld < 0.001f) totalWorld = 1.f;

        float targetDist = ambulanceProgress * totalWorld;
        float acc = 0.f;
        for (int i = 0; i < count - 1; i++) {
            if (acc + segLens[i] >= targetDist || i == count - 2) {
                float localT = (segLens[i] > 0.001f) ? ((targetDist - acc) / segLens[i]) : 1.f;
                if (localT < 0.f) localT = 0.f;
                if (localT > 1.f) localT = 1.f;

                float dx = pts[i + 1].x - pts[i].x;
                float dy = pts[i + 1].y - pts[i].y;
                ambulanceX = pts[i].x + dx * localT;
                ambulanceY = pts[i].y + dy * localT;
                ambulanceAngleDeg = std::atan2(dy, dx) * 57.2957795f;
                break;
            }
            acc += segLens[i];
        }
    }

    // Triggers a new emergency via SimulationEngine and shows toast + log entry
    void triggerSymptomEmergency(SimulationEngine& sim, const char* triggerLabel,
                                 const char* forcedSymptom = nullptr) {
        Patient p = sim.spawnEmergency(forcedSymptom);
        char place[48];
        getNodeLabel(sim, p.locationNodeId, place, sizeof(place));
        char msg[128];
        (void)triggerLabel;
        std::snprintf(msg, sizeof(msg), "#%d %s (Sev %d) at %s",
                      p.id, p.symptom, p.severity, place);
        addLog(msg);

        std::snprintf(toastText, sizeof(toastText), "NEW EMERGENCY #%d: %s (Sev %d) at %s",
                      p.id, p.symptom, p.severity, place);
        toastSeverity = p.severity;
        toastTimer = TOAST_DURATION;
        playSafe(alertSound);
    }

    // Triggers a mass casualty event with multiple simultaneous patients at one location
    void triggerMassCasualty(SimulationEngine& sim) {
        const char* eventName = "Accident";
        int nodeId = -1;
        int firstId = -1;
        int lastId = -1;
        int count = sim.spawnMassCasualtyEvent(&eventName, &nodeId, &firstId, &lastId);

        char place[48];
        getNodeLabel(sim, nodeId, place, sizeof(place));
        char msg[128];
        std::snprintf(msg, sizeof(msg), "MASS: %s at %s, %d pts #%d-#%d", eventName, place, count, firstId, lastId);
        addLog(msg);

        std::snprintf(toastText, sizeof(toastText), "MASS: %s at %s - %d patients (#%d-#%d)",
                      eventName, place, count, firstId, lastId);
        toastSeverity = 9;
        toastTimer = TOAST_DURATION + 1.f;
        playSafe(alertSound);
    }

    // Dispatches highest-priority patient via SimulationEngine
    void triggerDispatch(SimulationEngine& sim) {
        if (sim.isDispatchActive()) {
            addLog("Dispatch already active. Complete [C] first.");
            return;
        }
        if (!sim.dispatchNextEmergency()) {
            addLog("Dispatch skipped: queue empty or no ICU bed.");
        } else {
            manualCamera = false;
            Hospital h = sim.getTargetHospital();
            char msg[96];
            if (sim.wasLastDispatchMassCasualty()) {
                std::snprintf(msg, sizeof(msg), "Mass mode: %s (%.1f km, %d beds left)",
                              h.name, sim.getActiveRouteCost(), h.availableIcuBeds);
            } else {
                std::snprintf(msg, sizeof(msg), "Nearest hospital with beds: %s (%.1f km)",
                              h.name, sim.getActiveRouteCost());
            }
            addLog(msg);
        }
    }

    // Completes the active dispatch via SimulationEngine
    void triggerComplete(SimulationEngine& sim) {
        if (!sim.isDispatchActive()) {
            addLog("No active dispatch to complete.");
            return;
        }
        Patient p = sim.getCurrentPatient();
        Hospital h = sim.getTargetHospital();
        if (sim.completeCurrentDispatch()) {
            char msg[96];
            std::snprintf(msg, sizeof(msg), "Completed #%d -> %s.", p.id, h.name);
            addLog(msg);
            manualCamera = false;
            playSafe(arrivalSound);
        }
    }

public:
    // Initializes renderer state, HUD geometry, fallback font, and safe audio
    GuiRenderer()
        : fontLoaded(false),
          alertSound(nullptr),
          arrivalSound(nullptr),
          audioReady(false),
          sirenSound(nullptr),
          sirenMuted(false),
          sirenPlaying(false),
          zoomLevel(IDLE_OVERVIEW_ZOOM),
          panX(0.f),
          panY(0.f),
          manualCamera(false),
          cameraInitialized(false),
          isDraggingMap(false),
          lastMouseX(0.f),
          lastMouseY(0.f),
          hoverMouseX(0.f),
          hoverMouseY(0.f),
          mapMinX(0.f),
          mapMaxX(800.f),
          mapMinY(0.f),
          mapMaxY(600.f),
          baseScale(1.f),
          elapsedTime(0.f),
          sirenTimer(0.f),
          beaconPulse(0.f),
          wasDispatchActive(false),
          activeDispatchPatientId(-1),
          ambulanceProgress(0.f),
          totalRouteKm(0.f),
          ambulanceX(0.f),
          ambulanceY(0.f),
          ambulanceAngleDeg(0.f),
          ambulanceSpeedKmh(72.f),
          arrivedAtHospital(false),
          loggedHalfway(false),
          arrivedTimer(0.f),
          toastTimer(0.f),
          toastSeverity(0),
          searchMode(false),
          searchLen(0),
          showHistory(false),
          logCount(0) {
        toastText[0] = '\0';
        searchBuf[0] = '\0';
        btnZoomInRect = sf::FloatRect({16.f, 16.f}, {32.f, 32.f});
        btnZoomOutRect = sf::FloatRect({16.f, 52.f}, {32.f, 32.f});
        btnAutoCamRect = sf::FloatRect({16.f, 88.f}, {32.f, 32.f});
        btnDispatchRect = sf::FloatRect({SIDEBAR_X + 14.f, 14.f}, {172.f, 38.f});
        btnCompleteRect = sf::FloatRect({SIDEBAR_X + 194.f, 14.f}, {172.f, 38.f});

        for (int i = 0; i < 3; i++) {
            symptomRowRects[i] = sf::FloatRect({SIDEBAR_X + 26.f, 382.f + i * 48.f},
                                               {SIDEBAR_W - 52.f, 40.f});
        }

        initialize();
    }

    // Frees SFML sound objects safely before buffers are destroyed
    ~GuiRenderer() {
        try {
            if (sirenSound != nullptr) {
                sirenSound->stop();
                delete sirenSound;
                sirenSound = nullptr;
            }
            if (alertSound != nullptr) {
                alertSound->stop();
                delete alertSound;
                alertSound = nullptr;
            }
            if (arrivalSound != nullptr) {
                arrivalSound->stop();
                delete arrivalSound;
                arrivalSound = nullptr;
            }
        } catch (...) {
        }
    }

    // Loads font, initializes audio chimes safely, and logs startup status
    bool initialize() {
        if (!fontLoaded) {
            loadFallbackFont();
        }

        if (!audioReady) {
            try {
                bool okA = buildToneWav(alertBuffer, 880.f, 1174.66f);
                bool okB = buildToneWav(arrivalBuffer, 659.25f, 987.77f);
                bool okS = buildSirenWav(sirenBuffer);
                if (okA && okB) {
                    alertSound = new sf::Sound(alertBuffer);
                    arrivalSound = new sf::Sound(arrivalBuffer);
                    if (okS) {
                        sirenSound = new sf::Sound(sirenBuffer);
                        sirenSound->setLooping(true);
                        sirenSound->setVolume(60.f);
                    }
                    audioReady = true;
                } else {
                    std::printf("Audio init failed: could not build sound buffers.\n");
                }
            } catch (...) {
                audioReady = false;
                alertSound = nullptr;
                arrivalSound = nullptr;
            }
        }

        if (logCount == 0) {
            addLog("System Initialized...");
            copyText(logLines[logCount++], 96, "Ready");
        }
        return fontLoaded;
    }

    // Appends a timestamped message to the Live Status Log ring
    void addLog(const char* message) {
        if (message == nullptr) return;
        char ts[20];
        formatTimestamp(ts, sizeof(ts));

        char formatted[96];
        std::snprintf(formatted, sizeof(formatted), "%s %s", ts, message);

        if (logCount < MAX_LOG_LINES) {
            copyText(logLines[logCount++], 96, formatted);
        } else {
            for (int i = 0; i < MAX_LOG_LINES - 1; i++) {
                copyText(logLines[i], 96, logLines[i + 1]);
            }
            copyText(logLines[MAX_LOG_LINES - 1], 96, formatted);
        }
    }

    // Handles SFML 3 mouse, wheel, and keyboard events for map HUD and sidebar controls
    void handleEvent(const sf::Event& event, SimulationEngine& sim) {
        if (const auto* mm = event.getIf<sf::Event::MouseMoved>()) {
            hoverMouseX = static_cast<float>(mm->position.x);
            hoverMouseY = static_cast<float>(mm->position.y);
            if (isDraggingMap) {
                manualCamera = true;
                panX += (hoverMouseX - lastMouseX);
                panY += (hoverMouseY - lastMouseY);
                lastMouseX = hoverMouseX;
                lastMouseY = hoverMouseY;
            }
        } else if (const auto* mb = event.getIf<sf::Event::MouseButtonPressed>()) {
            if (mb->button == sf::Mouse::Button::Left) {
                float mx = static_cast<float>(mb->position.x);
                float my = static_cast<float>(mb->position.y);
                hoverMouseX = mx;
                hoverMouseY = my;

                if (btnZoomInRect.contains({mx, my})) {
                    manualCamera = true;
                    float nz = (zoomLevel * 1.18f > MAX_ZOOM) ? MAX_ZOOM : zoomLevel * 1.18f;
                    panX *= (nz / zoomLevel);
                    panY *= (nz / zoomLevel);
                    zoomLevel = nz;
                } else if (btnZoomOutRect.contains({mx, my})) {
                    manualCamera = true;
                    float nz = (zoomLevel * 0.85f < MIN_ZOOM) ? MIN_ZOOM : zoomLevel * 0.85f;
                    panX *= (nz / zoomLevel);
                    panY *= (nz / zoomLevel);
                    zoomLevel = nz;
                } else if (btnAutoCamRect.contains({mx, my})) {
                    manualCamera = false;
                } else if (btnDispatchRect.contains({mx, my})) {
                    triggerDispatch(sim);
                } else if (btnCompleteRect.contains({mx, my})) {
                    triggerComplete(sim);
                } else if (symptomRowRects[0].contains({mx, my})) {
                    triggerSymptomEmergency(sim, "Acute Chest Pain", "Chest Pain");
                } else if (symptomRowRects[1].contains({mx, my})) {
                    triggerSymptomEmergency(sim, "Hypoxia Detected", "Breathing Distress");
                } else if (symptomRowRects[2].contains({mx, my})) {
                    triggerSymptomEmergency(sim, "ECG Abnormality", "Cardiac Arrest");
                } else if (mx < MAP_W) {
                    isDraggingMap = true;
                    lastMouseX = mx;
                    lastMouseY = my;
                }
            }
        } else if (const auto* mr = event.getIf<sf::Event::MouseButtonReleased>()) {
            if (mr->button == sf::Mouse::Button::Left) {
                isDraggingMap = false;
            }
        } else if (const auto* mw = event.getIf<sf::Event::MouseWheelScrolled>()) {
            if (mw->wheel == sf::Mouse::Wheel::Vertical && hoverMouseX < MAP_W) {
                manualCamera = true;
                float factor = (mw->delta > 0.f) ? 1.12f : 0.89f;
                float nz = zoomLevel * factor;
                if (nz < MIN_ZOOM) nz = MIN_ZOOM;
                if (nz > MAX_ZOOM) nz = MAX_ZOOM;
                panX *= (nz / zoomLevel);
                panY *= (nz / zoomLevel);
                zoomLevel = nz;
            }
        } else if (const auto* te = event.getIf<sf::Event::TextEntered>()) {
            handleSearchText(te->unicode, sim);
        } else if (const auto* kp = event.getIf<sf::Event::KeyPressed>()) {
            if (searchMode) {
                // While typing an ID only F (cancel) is handled; other shortcuts are ignored
                if (kp->code == sf::Keyboard::Key::F) {
                    searchMode = false;
                }
                return;
            }
            if (kp->code == sf::Keyboard::Key::F) {
                searchMode = true;
                searchLen = 0;
                searchBuf[0] = '\0';
            } else if (kp->code == sf::Keyboard::Key::H) {
                showHistory = !showHistory;
            } else if (kp->code == sf::Keyboard::Key::D) {
                triggerDispatch(sim);
            } else if (kp->code == sf::Keyboard::Key::C) {
                triggerComplete(sim);
            } else if (kp->code == sf::Keyboard::Key::E || kp->code == sf::Keyboard::Key::N) {
                triggerSymptomEmergency(sim, "Emergency Alert");
            } else if (kp->code == sf::Keyboard::Key::X) {
                triggerMassCasualty(sim);
            } else if (kp->code == sf::Keyboard::Key::M) {
                sirenMuted = !sirenMuted;
                addLog(sirenMuted ? "Siren muted [M]" : "Siren unmuted [M]");
                setSirenPlaying(sim.isDispatchActive() && !arrivedAtHospital);
            } else if (kp->code == sf::Keyboard::Key::R) {
                manualCamera = false;
            } else if (kp->code == sf::Keyboard::Key::Equal || kp->code == sf::Keyboard::Key::Add) {
                manualCamera = true;
                float nz = (zoomLevel * 1.18f > MAX_ZOOM) ? MAX_ZOOM : zoomLevel * 1.18f;
                panX *= (nz / zoomLevel);
                panY *= (nz / zoomLevel);
                zoomLevel = nz;
            } else if (kp->code == sf::Keyboard::Key::Hyphen || kp->code == sf::Keyboard::Key::Subtract) {
                manualCamera = true;
                float nz = (zoomLevel * 0.85f < MIN_ZOOM) ? MIN_ZOOM : zoomLevel * 0.85f;
                panX *= (nz / zoomLevel);
                panY *= (nz / zoomLevel);
                zoomLevel = nz;
            }
        }
    }

    // Advances animations, camera tracking, and ambulance transport from emergency scene to hospital
    void update(float dt, SimulationEngine& sim) {
        if (dt < 0.f) dt = 0.f;
        if (dt > 0.1f) dt = 0.1f;

        elapsedTime += dt;
        if (toastTimer > 0.f) {
            toastTimer -= dt;
            if (toastTimer < 0.f) toastTimer = 0.f;
        }
        sirenTimer += dt;
        beaconPulse += dt * 2.4f;

        // Every 30 s each hospital below capacity regains one ICU bed
        int bedsFreed = sim.tickBedRelease(dt);
        if (bedsFreed > 0) {
            char bedMsg[96];
            std::snprintf(bedMsg, sizeof(bedMsg), "ICU bed restored at %d hospital%s",
                          bedsFreed, (bedsFreed == 1) ? "" : "s");
            addLog(bedMsg);
        }

        bool active = sim.isDispatchActive();
        if (active) {
            Patient cur = sim.getCurrentPatient();
            Hospital tgt = sim.getTargetHospital();
            if (!wasDispatchActive || cur.id != activeDispatchPatientId) {
                wasDispatchActive = true;
                activeDispatchPatientId = cur.id;
                ambulanceProgress = 0.f;
                arrivedAtHospital = false;
                loggedHalfway = false;
                arrivedTimer = 0.f;
                manualCamera = false;
                totalRouteKm = sim.getActiveRouteCost();
                if (totalRouteKm <= 0.f) totalRouteKm = 1.2f;

                char msg[96];
                std::snprintf(msg, sizeof(msg), "En route to %s (%.1f km)", tgt.name, totalRouteKm);
                addLog(msg);
                playSafe(alertSound);
            }

            if (!arrivedAtHospital) {
                float speedScale = 0.15f;
                ambulanceProgress += dt * speedScale;

                if (!loggedHalfway && ambulanceProgress >= 0.45f) {
                    loggedHalfway = true;
                    float rem = totalRouteKm * (1.f - ambulanceProgress);
                    char msg[96];
                    std::snprintf(msg, sizeof(msg), "Approx %.1f km to %s", rem, tgt.name);
                    addLog(msg);
                }

                if (ambulanceProgress >= 1.f) {
                    ambulanceProgress = 1.f;
                    arrivedAtHospital = true;
                    char msg[96];
                    std::snprintf(msg, sizeof(msg), "ARRIVED AT %s.", tgt.name);
                    addLog(msg);
                    addLog("Patient admitted to ICU.");
                    playSafe(arrivalSound);
                }
            } else {
                arrivedTimer += dt;
                if (arrivedTimer >= AUTO_COMPLETE_DELAY) {
                    triggerComplete(sim);
                }
            }

            updateAmbulanceKinematics(sim);
            setSirenPlaying(sim.isDispatchActive() && !arrivedAtHospital);
        } else {
            setSirenPlaying(false);
            wasDispatchActive = false;
            activeDispatchPatientId = -1;
            ambulanceProgress = 0.f;
            arrivedAtHospital = false;
            loggedHalfway = false;
            arrivedTimer = 0.f;
        }

        updateAutoCamera(dt, sim);
    }

    // Renders the clipped 900x760 map pane, HUD overlay, and 380x760 right sidebar
    void render(sf::RenderWindow& window, SimulationEngine& sim) {
        computeMapBounds(sim.getGraph());

        sf::View mapView(sf::FloatRect({0.f, 0.f}, {MAP_W, WIN_H}));
        mapView.setViewport(sf::FloatRect({0.f, 0.f}, {MAP_W / WIN_W, 1.f}));
        window.setView(mapView);

        drawCartographicBackdrop(window);
        drawRoads(window, sim.getGraph());
        drawNodesAndHospitals(window, sim);
        drawTargetBeacon(window, sim);
        drawAmbulance(window, sim);

        sf::View uiView(sf::FloatRect({0.f, 0.f}, {WIN_W, WIN_H}));
        uiView.setViewport(sf::FloatRect({0.f, 0.f}, {1.f, 1.f}));
        window.setView(uiView);

        drawMapHud(window);
        drawSidebar(window, sim);
        drawToast(window);
        drawSearchBar(window);
        drawHistoryPanel(window, sim);
    }
};

#endif // GUI_RENDERER_H