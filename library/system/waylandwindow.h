
//
//  FILE:  waylandwindow.h
//  DESC:  Wayland window implementation
//

#ifndef __waylandwindow_h__
#define __waylandwindow_h__

#ifdef __linux__

// Standard lib dependencies
#include <chrono>
#include <memory>
#include <string>
#include <cstdint>

// Game lib dependencies
#include <system/iwindow.h>

// Forward declaration(s)
struct wl_display;
struct wl_registry;
struct wl_compositor;
struct wl_surface;
struct wl_seat;
struct wl_keyboard;
struct wl_callback;
struct wl_event_queue;
struct wl_pointer;
struct wl_output;
struct wl_shm;
struct wl_buffer;
struct wl_cursor_theme;
struct wl_cursor;
struct xdg_wm_base;
struct xdg_surface;
struct xdg_toplevel;
struct zxdg_decoration_manager_v1;
struct zxdg_toplevel_decoration_v1;
struct org_kde_plasma_shell;
struct org_kde_plasma_surface;
struct zwp_pointer_constraints_v1;
struct zwp_confined_pointer_v1;
struct wp_cursor_shape_manager_v1;
struct wp_cursor_shape_device_v1;

class CWaylandWindow : public IWindow
{
public:

    // Constructor
    CWaylandWindow();

    // Destructor
    ~CWaylandWindow();

    // Create the window
    void Create(int width, int height, const char* title = "") override;

    // Destroy the window
    void Destroy() override;

    // Show or hide the window
    void Show(bool visible) override;

    // Show or hide the mouse pointer over the window
    void SetMouseVisible(bool visible) override;

    // Confine or release the mouse pointer to the window
    void SetMouseLocked(bool locked) override;

    // Can the mouse pointer be locked to the window
    bool CanLockMouse() const override;

    // Set the window title
    void SetTitle(const std::string& title) override;

    // Set full screen mode
    void SetFullScreen(bool fullscreen) override;

    // Set the windowed size of the client area
    void SetSize(int width, int height) override;

    // Center a windowed window of the given client size on the screen
    void CenterWindow(int width, int height) override;

    // Get the size of the output's current mode
    void GetDesktopSize(int & width, int & height) override;

    // Poll native events and push them to the event queue
    void PollEvents() override;

    // Display frame pacing through wayland frame callbacks. A callback is
    // requested before the Vulkan present commits the surface, their arrival
    // times report the compositor's refresh, and WaitFramePacing dispatches
    // window events until the paced frame start.
    bool BeginFrameSync() override;
    bool TakeFrameSyncTime( std::chrono::steady_clock::time_point & time ) override;
    void WaitFramePacing( std::chrono::steady_clock::time_point deadline ) override;

    // Get the Vulkan instance extension the window's surface needs
    const char* GetVulkanSurfaceExtension() const override;

    // Create a Vulkan surface for the window
    VkSurfaceKHR CreateVulkanSurface(VkInstance instance) override;

    // --- Wayland listener callbacks (must be public for C callbacks) ---

    // Registry
    void OnRegistryGlobal(struct wl_registry* registry, uint32_t name,
                          const char* interface, uint32_t version);

    // xdg_wm_base
    void OnWmBasePing(struct xdg_wm_base* wmBase, uint32_t serial);

    // xdg_surface
    void OnXdgSurfaceConfigure(struct xdg_surface* surface, uint32_t serial);

    // xdg_toplevel
    void OnToplevelConfigure(struct xdg_toplevel* toplevel, int32_t width,
                             int32_t height, struct wl_array* states);
    void OnToplevelClose(struct xdg_toplevel* toplevel);

    // wl_output
    void OnOutputGeometry(int32_t x, int32_t y);
    void OnOutputMode(uint32_t flags, int32_t width, int32_t height);

    // wl_keyboard
    void OnKeyboardKey(struct wl_keyboard* keyboard, uint32_t serial,
                       uint32_t time, uint32_t key, uint32_t state);
    void OnKeyboardEnter(struct wl_keyboard* keyboard, uint32_t serial,
                         struct wl_surface* surface, struct wl_array* keys);
    void OnKeyboardLeave(struct wl_keyboard* keyboard, uint32_t serial,
                         struct wl_surface* surface);

    // wl_pointer
    void OnPointerEnter(struct wl_pointer* pointer, uint32_t serial,
                        struct wl_surface* surface, int32_t sx, int32_t sy);
    void OnPointerLeave(struct wl_pointer* pointer, uint32_t serial,
                        struct wl_surface* surface);
    void OnPointerMotion(struct wl_pointer* pointer, uint32_t time,
                         int32_t x, int32_t y);
    void OnPointerButton(struct wl_pointer* pointer, uint32_t serial,
                         uint32_t time, uint32_t button, uint32_t state);
    void OnPointerAxis(uint32_t axis, int32_t value);
    void OnPointerAxisDiscrete(uint32_t axis, int32_t discrete);
    void OnPointerFrame();

    // wl_callback
    void OnFrameSyncDone(struct wl_callback* callback, uint32_t time);

private:

    // Apply the cursor visibility and pointer confinement state
    void ApplyMouseCursor();
    void ApplyMouseLock();
    bool EnsureDefaultCursor();
    bool ShowDefaultCursor();
    bool CanHideCursor() const;

    // Wayland globals
    struct wl_display* m_pDisplay;
    struct wl_registry* m_pRegistry;
    struct wl_compositor* m_pCompositor;
    struct wl_surface* m_pSurface;
    struct wl_seat* m_pSeat;
    struct wl_keyboard* m_pKeyboard;
    struct wl_pointer* m_pPointer;
    struct wl_output* m_pOutput;
    struct wl_shm* m_pShm;
    struct zwp_pointer_constraints_v1* m_pPointerConstraints;
    struct zwp_confined_pointer_v1* m_pConfinedPointer;
    struct wp_cursor_shape_manager_v1* m_pCursorShapeManager;
    struct wp_cursor_shape_device_v1* m_pCursorShapeDevice;
    struct wl_cursor_theme* m_pCursorTheme;
    struct wl_cursor* m_pDefaultCursor;
    struct wl_surface* m_pCursorSurface;

    // xdg shell
    struct xdg_wm_base* m_pWmBase;
    struct xdg_surface* m_pXdgSurface;
    struct xdg_toplevel* m_pToplevel;

    // Server-side decorations
    struct zxdg_decoration_manager_v1* m_pDecorationManager;
    struct zxdg_toplevel_decoration_v1* m_pDecoration;

    // KDE plasma shell positioning, when the compositor provides it
    struct org_kde_plasma_shell* m_pPlasmaShell;
    struct org_kde_plasma_surface* m_pPlasmaSurface;

    // Track state
    bool m_configured;
    bool m_fullscreen;
    int m_width;
    int m_height;

    // The size of the last resize event, or the configured size
    int m_reportedWidth;
    int m_reportedHeight;

    // The windowed size the client picks when the compositor leaves it
    // up to the client, such as after leaving full screen
    int m_windowedWidth;
    int m_windowedHeight;

    // The output's position and current mode. 0 x 0 until the compositor sends it.
    int m_desktopX;
    int m_desktopY;
    int m_desktopWidth;
    int m_desktopHeight;

    // Last known mouse position (for relative motion)
    int m_lastMouseX;
    int m_lastMouseY;

    // Pointer and focus state for cursor visibility and confinement
    uint32_t m_pointerEnterSerial;
    bool m_pointerInside;
    bool m_focused;
    bool m_mouseHidden;
    bool m_mouseLocked;
    bool m_cursorHidden;

    // Wheel scroll collected until the pointer frame event, per axis
    // (0 vertical, 1 horizontal): smooth amounts and wheel notches
    float m_wheelValue[2];
    int m_wheelDiscrete[2];
    bool m_wheelHasDiscrete[2];

    // The frame callbacks' event queue, the pending callbacks, and the
    // latest completed callback time.
    static constexpr int MAX_FRAME_CALLBACKS = 4;
    struct wl_event_queue* m_pFrameQueue;
    struct wl_callback* m_pFrameCallbacks[MAX_FRAME_CALLBACKS];
    bool m_hasFrameSyncTime;
    std::chrono::steady_clock::time_point m_lastFrameSyncTime;
};

#endif

#endif
