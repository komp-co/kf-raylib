// The C half of the wrapper. raylib is opened at run time rather than linked,
// since a kf.toml cannot name a library to link; raylib.h supplies the types.
//
// raylib's structs stay on this side: KFlat passes numbers, and holds a
// texture, sound or music as an opaque pointer.

#include <dlfcn.h>
#include <raylib.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#define RAYLIB_FUNCTIONS(X) \
    X(InitWindow) X(CloseWindow) X(WindowShouldClose) X(IsWindowReady) X(SetConfigFlags) \
    X(SetTraceLogLevel) X(SetTargetFPS) X(GetFrameTime) X(GetTime) X(GetFPS) X(GetScreenWidth) \
    X(GetScreenHeight) X(SetWindowTitle) X(ToggleBorderlessWindowed) X(SetExitKey) X(ShowCursor) \
    X(HideCursor) X(BeginDrawing) X(EndDrawing) X(ClearBackground) X(BeginMode2D) X(EndMode2D) \
    X(GetScreenToWorld2D) X(GetWorldToScreen2D) X(DrawRectangleRec) X(DrawRectangleLinesEx) \
    X(DrawCircleV) X(DrawCircleLinesV) X(DrawLineEx) X(DrawTriangle) X(DrawText) X(MeasureText) \
    X(LoadTexture) X(UnloadTexture) X(IsTextureValid) X(SetTextureFilter) X(DrawTexturePro) \
    X(LoadImageFromScreen) X(ExportImage) X(UnloadImage) X(IsKeyDown) X(IsKeyPressed) \
    X(IsKeyReleased) X(IsMouseButtonDown) X(IsMouseButtonPressed) X(IsMouseButtonReleased) \
    X(GetMousePosition) X(GetMouseDelta) X(GetMouseWheelMove) X(InitAudioDevice) \
    X(CloseAudioDevice) X(IsAudioDeviceReady) X(LoadSound) X(UnloadSound) X(IsSoundValid) \
    X(PlaySound) X(StopSound) X(IsSoundPlaying) X(SetSoundVolume) X(SetSoundPitch) \
    X(LoadMusicStream) X(UnloadMusicStream) X(IsMusicValid) X(PlayMusicStream) \
    X(UpdateMusicStream) X(StopMusicStream) X(PauseMusicStream) X(ResumeMusicStream) \
    X(SetMusicVolume) X(GetRandomValue)

static struct {
#define DECLARE(name) __typeof__(name)* name;
    RAYLIB_FUNCTIONS(DECLARE)
#undef DECLARE
    void (*rlDrawRenderBatchActive)(void);
} rl;

static bool rl_loaded = false;
static bool window_open = false;
// Counts windows, so a texture knows whether its own is still the open one.
static uint32_t window_number = 0;
static bool frame_open = false;
static bool camera_active = false;

static void* open_library(void) {
#ifdef __APPLE__
    const char* names[] = {"libraylib.dylib", "/opt/homebrew/lib/libraylib.dylib", "/usr/local/lib/libraylib.dylib"};
#else
    const char* names[] = {"libraylib.so", "libraylib.so." RAYLIB_VERSION};
#endif
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        void* library = dlopen(names[i], RTLD_NOW | RTLD_LOCAL);
        if (library) return library;
    }
    return NULL;
}

bool kf_rl_available(void) {
    if (rl_loaded) return true;
    void* library = open_library();
    if (!library) return false;
#define RESOLVE(name) \
    *(void**)&rl.name = dlsym(library, #name); \
    if (!rl.name) return false;
    RAYLIB_FUNCTIONS(RESOLVE)
    RESOLVE(rlDrawRenderBatchActive)
#undef RESOLVE
    rl.SetTraceLogLevel(LOG_WARNING);
    rl_loaded = true;
    return true;
}

static Color unpack(uint32_t rgba) {
    return (Color){rgba >> 24, (rgba >> 16) & 255, (rgba >> 8) & 255, rgba & 255};
}

// ── Window ─────────────────────────────────────────────────────────────

bool kf_rl_window_is_open(void) { return window_open; }

bool kf_rl_window_open(const char* title, int32_t width, int32_t height, bool resizable, bool hidden) {
    rl.SetConfigFlags((resizable ? FLAG_WINDOW_RESIZABLE : 0) | (hidden ? FLAG_WINDOW_HIDDEN : 0));
    rl.InitWindow(width, height, title);
    if (!rl.IsWindowReady()) return false;
    rl.SetTargetFPS(60);
    window_open = true;
    window_number++;
    return true;
}

void kf_rl_window_close(void) {
    rl.CloseWindow();
    window_open = false;
    frame_open = false;
    camera_active = false;
}

bool kf_rl_window_should_close(void) { return rl.WindowShouldClose(); }
void kf_rl_window_set_fps(int32_t fps) { rl.SetTargetFPS(fps); }
int32_t kf_rl_window_fps(void) { return rl.GetFPS(); }
float kf_rl_window_delta(void) { return rl.GetFrameTime(); }
double kf_rl_window_elapsed(void) { return rl.GetTime(); }
int32_t kf_rl_window_width(void) { return rl.GetScreenWidth(); }
int32_t kf_rl_window_height(void) { return rl.GetScreenHeight(); }
void kf_rl_window_set_title(const char* title) { rl.SetWindowTitle(title); }
void kf_rl_window_toggle_fullscreen(void) { rl.ToggleBorderlessWindowed(); }
void kf_rl_window_escape_closes(bool closes) { rl.SetExitKey(closes ? KEY_ESCAPE : KEY_NULL); }
void kf_rl_window_show_cursor(bool shown) {
    if (shown) rl.ShowCursor(); else rl.HideCursor();
}

// ── Frame ──────────────────────────────────────────────────────────────

bool kf_rl_frame_begin(void) {
    if (frame_open) return false;
    frame_open = true;
    rl.BeginDrawing();
    return true;
}

void kf_rl_camera_end(void) {
    if (camera_active) rl.EndMode2D();
    camera_active = false;
}

void kf_rl_frame_end(void) {
    kf_rl_camera_end();
    rl.EndDrawing();
    frame_open = false;
}

static Camera2D camera_of(float tx, float ty, float ox, float oy, float zoom, float rotation) {
    return (Camera2D){.offset = {ox, oy}, .target = {tx, ty}, .rotation = rotation, .zoom = zoom};
}

void kf_rl_camera_begin(float tx, float ty, float ox, float oy, float zoom, float rotation) {
    kf_rl_camera_end();
    rl.BeginMode2D(camera_of(tx, ty, ox, oy, zoom, rotation));
    camera_active = true;
}

// One coordinate per call: `axis` 0 is x, 1 is y.
float kf_rl_camera_to_world(float x, float y, float tx, float ty, float ox, float oy, float zoom, float rotation,
                            int32_t axis) {
    Vector2 at = rl.GetScreenToWorld2D((Vector2){x, y}, camera_of(tx, ty, ox, oy, zoom, rotation));
    return axis == 0 ? at.x : at.y;
}

float kf_rl_camera_to_screen(float x, float y, float tx, float ty, float ox, float oy, float zoom, float rotation,
                             int32_t axis) {
    Vector2 at = rl.GetWorldToScreen2D((Vector2){x, y}, camera_of(tx, ty, ox, oy, zoom, rotation));
    return axis == 0 ? at.x : at.y;
}

void kf_rl_clear(uint32_t color) { rl.ClearBackground(unpack(color)); }

void kf_rl_rect(float x, float y, float w, float h, uint32_t color) {
    rl.DrawRectangleRec((Rectangle){x, y, w, h}, unpack(color));
}

void kf_rl_rect_outline(float x, float y, float w, float h, float thickness, uint32_t color) {
    rl.DrawRectangleLinesEx((Rectangle){x, y, w, h}, thickness, unpack(color));
}

void kf_rl_circle(float x, float y, float radius, uint32_t color) {
    rl.DrawCircleV((Vector2){x, y}, radius, unpack(color));
}

void kf_rl_circle_outline(float x, float y, float radius, uint32_t color) {
    rl.DrawCircleLinesV((Vector2){x, y}, radius, unpack(color));
}

void kf_rl_line(float x1, float y1, float x2, float y2, float thickness, uint32_t color) {
    rl.DrawLineEx((Vector2){x1, y1}, (Vector2){x2, y2}, thickness, unpack(color));
}

// raylib draws only counter-clockwise triangles, so the corners are put in
// that order first.
void kf_rl_triangle(float ax, float ay, float bx, float by, float cx, float cy, uint32_t color) {
    Vector2 a = {ax, ay}, b = {bx, by}, c = {cx, cy};
    bool clockwise = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax) > 0;
    rl.DrawTriangle(a, clockwise ? c : b, clockwise ? b : c, unpack(color));
}

void kf_rl_text(const char* text, float x, float y, int32_t size, uint32_t color) {
    rl.DrawText(text, (int)x, (int)y, size, unpack(color));
}

int32_t kf_rl_text_width(const char* text, int32_t size) { return rl.MeasureText(text, size); }

bool kf_rl_frame_save(const char* path) {
    rl.rlDrawRenderBatchActive();
    Image image = rl.LoadImageFromScreen();
    bool saved = rl.ExportImage(image, path);
    rl.UnloadImage(image);
    return saved;
}

// ── Textures ───────────────────────────────────────────────────────────

typedef struct {
    Texture2D texture;
    uint32_t window;
} kf_rl_texture;

static bool texture_usable(const kf_rl_texture* t) { return window_open && t->window == window_number; }

uint8_t* kf_rl_texture_load(const char* path, bool smooth) {
    Texture2D texture = rl.LoadTexture(path);
    if (!rl.IsTextureValid(texture)) return NULL;
    rl.SetTextureFilter(texture, smooth ? TEXTURE_FILTER_BILINEAR : TEXTURE_FILTER_POINT);
    kf_rl_texture* t = malloc(sizeof *t);
    if (!t) abort();
    *t = (kf_rl_texture){texture, window_number};
    return (uint8_t*)t;
}

// Closing a window frees its textures with the graphics context, so one that
// outlives its window has only its own memory left to give back.
void kf_rl_texture_free(uint8_t* handle) {
    kf_rl_texture* t = (kf_rl_texture*)handle;
    if (texture_usable(t)) rl.UnloadTexture(t->texture);
    free(t);
}

int32_t kf_rl_texture_width(uint8_t* handle) { return ((kf_rl_texture*)handle)->texture.width; }
int32_t kf_rl_texture_height(uint8_t* handle) { return ((kf_rl_texture*)handle)->texture.height; }

// Rotates about the target's centre. A negative source size mirrors.
void kf_rl_texture_draw(uint8_t* handle, float sx, float sy, float sw, float sh, float x, float y, float w, float h,
                        float rotation, uint32_t tint) {
    kf_rl_texture* t = (kf_rl_texture*)handle;
    if (!texture_usable(t)) return;
    Rectangle target = {x + w / 2, y + h / 2, w, h};
    rl.DrawTexturePro(t->texture, (Rectangle){sx, sy, sw, sh}, target, (Vector2){w / 2, h / 2}, rotation, unpack(tint));
}

// ── Input ──────────────────────────────────────────────────────────────
//
// Nothing is held or moved while no window is open.

bool kf_rl_key_down(int32_t key) { return window_open && rl.IsKeyDown(key); }
bool kf_rl_key_pressed(int32_t key) { return window_open && rl.IsKeyPressed(key); }
bool kf_rl_key_released(int32_t key) { return window_open && rl.IsKeyReleased(key); }
bool kf_rl_button_down(int32_t button) { return window_open && rl.IsMouseButtonDown(button); }
bool kf_rl_button_pressed(int32_t button) { return window_open && rl.IsMouseButtonPressed(button); }
bool kf_rl_button_released(int32_t button) { return window_open && rl.IsMouseButtonReleased(button); }
float kf_rl_mouse_x(void) { return window_open ? rl.GetMousePosition().x : 0; }
float kf_rl_mouse_y(void) { return window_open ? rl.GetMousePosition().y : 0; }
float kf_rl_mouse_dx(void) { return window_open ? rl.GetMouseDelta().x : 0; }
float kf_rl_mouse_dy(void) { return window_open ? rl.GetMouseDelta().y : 0; }
float kf_rl_mouse_wheel(void) { return window_open ? rl.GetMouseWheelMove() : 0; }

// ── Audio ──────────────────────────────────────────────────────────────

static void close_audio(void) { rl.CloseAudioDevice(); }

// Opens the device at the first use and closes it as the program exits, after
// every sound has been dropped.
bool kf_rl_audio_ready(void) {
    if (rl.IsAudioDeviceReady()) return true;
    rl.InitAudioDevice();
    if (!rl.IsAudioDeviceReady()) return false;
    atexit(close_audio);
    return true;
}

uint8_t* kf_rl_sound_load(const char* path) {
    Sound sound = rl.LoadSound(path);
    if (!rl.IsSoundValid(sound)) return NULL;
    Sound* held = malloc(sizeof *held);
    if (!held) abort();
    *held = sound;
    return (uint8_t*)held;
}

void kf_rl_sound_free(uint8_t* handle) {
    rl.UnloadSound(*(Sound*)handle);
    free(handle);
}

void kf_rl_sound_play(uint8_t* handle) { rl.PlaySound(*(Sound*)handle); }
void kf_rl_sound_stop(uint8_t* handle) { rl.StopSound(*(Sound*)handle); }
bool kf_rl_sound_playing(uint8_t* handle) { return rl.IsSoundPlaying(*(Sound*)handle); }
void kf_rl_sound_volume(uint8_t* handle, float volume) { rl.SetSoundVolume(*(Sound*)handle, volume); }
void kf_rl_sound_pitch(uint8_t* handle, float pitch) { rl.SetSoundPitch(*(Sound*)handle, pitch); }

uint8_t* kf_rl_music_load(const char* path) {
    Music music = rl.LoadMusicStream(path);
    if (!rl.IsMusicValid(music)) return NULL;
    Music* held = malloc(sizeof *held);
    if (!held) abort();
    *held = music;
    return (uint8_t*)held;
}

void kf_rl_music_free(uint8_t* handle) {
    rl.UnloadMusicStream(*(Music*)handle);
    free(handle);
}

void kf_rl_music_play(uint8_t* handle) { rl.PlayMusicStream(*(Music*)handle); }
void kf_rl_music_update(uint8_t* handle) { rl.UpdateMusicStream(*(Music*)handle); }
void kf_rl_music_stop(uint8_t* handle) { rl.StopMusicStream(*(Music*)handle); }
void kf_rl_music_pause(uint8_t* handle) { rl.PauseMusicStream(*(Music*)handle); }
void kf_rl_music_resume(uint8_t* handle) { rl.ResumeMusicStream(*(Music*)handle); }
void kf_rl_music_volume(uint8_t* handle, float volume) { rl.SetMusicVolume(*(Music*)handle, volume); }

// ── Random ─────────────────────────────────────────────────────────────

int32_t kf_rl_random(int32_t low, int32_t high) { return rl.GetRandomValue(low, high); }
