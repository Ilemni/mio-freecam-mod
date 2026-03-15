#include "freecam.h"
#include "mio-modding-api.h"
#include "dllmain.h"
#include "keybind.h"

#include <algorithm>
#include <numbers>

namespace {
    namespace Addresses {
        void* cameraPosAddr = nullptr;
        void* cameraPosAddr2 = nullptr;
        void* cameraYawAddr = nullptr;
        void* cameraPitchAddr = nullptr;

        void* cameraSetXYOpAddr = nullptr;
        void* cameraSetZOpAddr = nullptr;

        char* cameraSetXYOpOriginalBytes = nullptr;
        char* cameraSetZOpOriginalBytes = nullptr;

        auto LoadMemoryAddresses() -> bool {
            HMODULE h_module = GetModuleHandleA("mio.exe");
            if (!h_module) {
                LogMessage("ERROR: Failed to get mio.exe module handle!");
                return false;
            }

            const uintptr_t base_addr = reinterpret_cast<uintptr_t>(h_module);
            cameraPosAddr = reinterpret_cast<void*>(base_addr + 0x111350c); // NOLINT(performance-no-int-to-ptr)
            cameraPosAddr2 = reinterpret_cast<void*>(base_addr + 0x1114464); // NOLINT(performance-no-int-to-ptr)
            cameraYawAddr = reinterpret_cast<void*>(base_addr + 0x1114480); // NOLINT(performance-no-int-to-ptr)
            cameraPitchAddr = reinterpret_cast<void*>(base_addr + 0x111447C); // NOLINT(performance-no-int-to-ptr)

            cameraSetXYOpAddr = reinterpret_cast<void*>(base_addr + 0x00B1283D); // NOLINT(performance-no-int-to-ptr)
            cameraSetZOpAddr = reinterpret_cast<void*>(base_addr + 0x00B12845); // NOLINT(performance-no-int-to-ptr)
            cameraSetXYOpOriginalBytes = new char[8];
            cameraSetZOpOriginalBytes = new char[9];
            ModAPI::Util::ReadMemory(cameraSetXYOpAddr, cameraSetXYOpOriginalBytes, 8);
            ModAPI::Util::ReadMemory(cameraSetZOpAddr, cameraSetZOpOriginalBytes, 9);
            return true;
        }
    }

    namespace Camera {
        Vector3 GetCameraLocation() {
            return *static_cast<Vector3*>(Addresses::cameraPosAddr2);
        }

        void SetCameraLocation(const Vector3 loc) {
            auto camAddress = Addresses::cameraPosAddr;
            ModAPI::Util::WriteMemoryTyped(camAddress, loc);

            camAddress = Addresses::cameraPosAddr2;
            ModAPI::Util::WriteMemoryTyped(camAddress, loc);
        }

        Vector2 GetCameraRotation() {
            auto rot = Vector2(0, 0);
            rot.x = *static_cast<float*>(Addresses::cameraYawAddr);
            rot.y = *static_cast<float*>(Addresses::cameraPitchAddr);
            return rot;
        }

        void SetCameraRotation(const Vector2 rot) {
            const auto yawPtr = Addresses::cameraYawAddr;
            const auto pitchPtr = Addresses::cameraPitchAddr;
            ModAPI::Util::WriteMemoryTyped(yawPtr, rot.x);
            ModAPI::Util::WriteMemoryTyped(pitchPtr, rot.y);
        }

        void DisableVanillaCameraMovement() {
            // Disable vanilla camera movement by NOPing the instructions that set the camera position each frame, we'll handle it ourselves in the mod tick
            ModAPI::Util::NopBytes(Addresses::cameraSetXYOpAddr, 8);
            ModAPI::Util::NopBytes(Addresses::cameraSetZOpAddr, 9);
        }

        void RestoreVanillaCameraMovement() {
            ModAPI::Util::WriteMemory(Addresses::cameraSetXYOpAddr, Addresses::cameraSetXYOpOriginalBytes, 8);
            ModAPI::Util::WriteMemory(Addresses::cameraSetZOpAddr, Addresses::cameraSetZOpOriginalBytes, 9);
        }
    }

    namespace Input {
        keybind* toggleFreecam = &keybinds[0];
        keybind* moveForward = &keybinds[1];
        keybind* moveLeft = &keybinds[2];
        keybind* moveBackward = &keybinds[3];
        keybind* moveRight = &keybinds[4];
        keybind* moveUp = &keybinds[5];
        keybind* moveDown = &keybinds[6];
        keybind* decreaseSpeed = &keybinds[7];
        keybind* increaseSpeed = &keybinds[8];
        keybind* sprint = &keybinds[9];
        keybind* rotCamUp = &keybinds[10];
        keybind* rotCamLeft = &keybinds[11];
        keybind* rotCamDown = &keybinds[12];
        keybind* rotCamRight = &keybinds[13];
        keybind* reloadConfig = &keybinds[14];
        keybind* printPosition = &keybinds[15];
    }

    HWND mioHwnd = nullptr;

    // Gameplay vars
    auto lastLocation = Vector3(0, 0, 0); // Location of camera during previous mod tick
    auto currentLocation = Vector3(0, 0, 0);
    auto deltaVect = Vector3(0, 0, 0);

    auto lastRotation = Vector2(0, 0); // Rotation of camera during previous mod tick
    auto currentRotation = Vector2(0, 0);
    auto deltaRotate = Vector2(0, 0);

    float speed = 0.125f;
    float angularSpeed = 0.00390625f;
    bool isFreecam = false;

    void RotateVector(Vector3* v, const Vector2 r) {
        //X Y Rotation
        const float cosa = std::cos(r.x), cosb = std::cos(r.y);
        const float sina = std::sin(r.x), sinb = std::sin(r.y);

        const float xx = cosa * cosb;
        const float xy = -sina;
        const float xz = cosa * sinb;

        const float yx = sina * cosb;
        const float yy = cosa;
        const float yz = sina * sinb;

        const float zx = -sinb;
        const float zz = cosb;

        const float px = v->z, py = v->x, pz = v->y;
        v->x = yx * px + yy * py + yz * pz;
        v->y = zx * px + zz * pz;
        v->z = xx * px + xy * py + xz * pz;
    }

    void LoadKeybinds() {
        *Input::toggleFreecam = {.name = "ToggleFreecam", .keycode = VK_RETURN, .hold = false};
        *Input::moveForward = {.name = "MoveForward", .keycode = 0x57 /* W */, .hold = true};
        *Input::moveLeft = {.name = "MoveLeft", .keycode = 0x41 /* A */, .hold = true};
        *Input::moveBackward = {.name = "MoveBackward", .keycode = 0x53 /* S */, .hold = true};
        *Input::moveRight = {.name = "MoveRight", .keycode = 0x44 /* D */, .hold = true};
        *Input::moveUp = {.name = "MoveUp", .keycode = VK_SPACE, .hold = true};
        *Input::moveDown = {.name = "MoveDown", .keycode = VK_LCONTROL, .hold = true};
        *Input::sprint = {.name = "Sprint", .keycode = VK_LSHIFT, .hold = true};
        *Input::decreaseSpeed = {.name = "DecreaseSpeed", .keycode = 0x51 /* Q */, .hold = false};
        *Input::increaseSpeed = {.name = "IncreaseSpeed", .keycode = 0x45 /* E */, .hold = false};
        *Input::rotCamLeft = {.name = "RotateCameraLeft", .keycode = VK_LEFT, .hold = true};
        *Input::rotCamRight = {.name = "RotateCameraRight", .keycode = VK_RIGHT, .hold = true};
        *Input::rotCamDown = {.name = "RotateCameraDown", .keycode = VK_DOWN, .hold = true};
        *Input::rotCamUp = {.name = "RotateCameraUp", .keycode = VK_UP, .hold = true};
        *Input::printPosition = {.name = "PrintPosition", .keycode = VK_ADD, .hold = false};
        *Input::reloadConfig = {.name = "ReloadConfig", .keycode = VK_DELETE, .hold = false};

        ReadKeybindConfig();
    }

    void UpdateInput() {
        if (GetForegroundWindow() != mioHwnd) {
            // Clear input when not focused
            std::ranges::fill(current, 0);
            current.swap(previous);
            return;
        }

        const unsigned long idActive = GetWindowThreadProcessId(mioHwnd, nullptr);
        if (AttachThreadInput(GetCurrentThreadId(), idActive, TRUE)) {
            GetKeyState(0);
            current.swap(previous);
            GetKeyboardState(current.data());

            AttachThreadInput(GetCurrentThreadId(), idActive, FALSE);
        }
    }
}

DWORD WINAPI Freecam(LPVOID) {
    Addresses::LoadMemoryAddresses();

    LoadKeybinds();

    // Looking for game window
    while (!mioHwnd) {
        mioHwnd = FindWindowW(nullptr, L"MIO");
        if (mioHwnd)
            LogMessage("Found game window! {:#16x}", reinterpret_cast<uintptr_t>(mioHwnd));
        else
            Sleep(100);
    }

    while (true) {
        Sleep(1); // Update every 1ms, 10ms is a bit too jittery
        UpdateInput();

        currentLocation = Camera::GetCameraLocation(); // Gets the camera's location
        currentRotation = Camera::GetCameraRotation();

        if (Input::reloadConfig->active()) {
            ReadKeybindConfig();
        }

        // Debug print location
        if (Input::printPosition->active()) {
            LogMessage("Camera location: {:.2f}, {:.2f}, {:.2f}", currentLocation.x, currentLocation.y,
                       currentLocation.z);
        }

        // Cancel freecam if not a valid location (e.g. main menu or credits)
        if (currentLocation.x == -1 && currentLocation.y == -1 && currentLocation.z == -1) { // NOLINT(clang-diagnostic-float-equal)
            if (isFreecam) {
                isFreecam = false;
                printf("Freecam disabled (invalid location)\n");
            }
            Sleep(10);
            continue;
        }

        // Toggle freecam
        if (Input::toggleFreecam->active()) {
            isFreecam = !isFreecam;
            if (isFreecam) {
                Camera::DisableVanillaCameraMovement();
            }
            else {
                Camera::RestoreVanillaCameraMovement();
            }

            LogMessage("Freecam {}", isFreecam ? "enabled." : "disabled.");
            lastLocation = currentLocation;
            lastRotation = currentRotation;
        }

        // Speed modifiers
        if (Input::decreaseSpeed->active()) {
            speed *= 0.5f;
        }
        if (Input::increaseSpeed->active()) {
            speed *= 2.0f;
        }

        if (!isFreecam) continue;

        // Main freecam logic
        currentLocation = lastLocation;
        currentRotation = lastRotation;

        // Movement input
        // Modifies deltaVect
        deltaVect = Vector3(0, 0, 0);
        if (Input::moveLeft->active()) {
            deltaVect.x -= speed;
        }
        if (Input::moveRight->active()) {
            deltaVect.x += speed;
        }
        if (Input::moveDown->active()) {
            deltaVect.y -= speed;
        }
        if (Input::moveUp->active()) {
            deltaVect.y += speed;
        }
        if (Input::moveBackward->active()) {
            deltaVect.z += speed;
        }
        if (Input::moveForward->active()) {
            deltaVect.z -= speed;
        }

        // Rotate camera
        // Modifies deltaRotate
        deltaRotate = Vector2(0, 0);
        if (Input::rotCamLeft->active()) {
            deltaRotate.x += angularSpeed;
        }
        if (Input::rotCamRight->active()) {
            deltaRotate.x -= angularSpeed;
        }
        if (Input::rotCamDown->active()) {
            deltaRotate.y -= angularSpeed;
        }
        if (Input::rotCamUp->active()) {
            deltaRotate.y += angularSpeed;
        }

        if (deltaRotate.x != 0 || deltaRotate.y != 0) { // NOLINT(clang-diagnostic-float-equal)
            currentRotation.x = std::fmod(currentRotation.x + deltaRotate.x, 2 * std::numbers::pi_v<float>);
            currentRotation.y = std::clamp(currentRotation.y + deltaRotate.y, -1.5f, 1.5f); // NOLINT(clang-diagnostic-float-equal, clang-diagnostic-float-equal)
        }

        if (deltaVect.x != 0 || deltaVect.y != 0 || deltaVect.z != 0) { // NOLINT(clang-diagnostic-float-equal)
            if (Input::sprint->active()) {
                deltaVect.x *= 4.0f;
                deltaVect.y *= 4.0f;
                deltaVect.z *= 4.0f;
            }
            RotateVector(&deltaVect, currentRotation);

            currentLocation.x += deltaVect.x;
            currentLocation.y += deltaVect.y;
            currentLocation.z += deltaVect.z;
        }

        Camera::SetCameraLocation(currentLocation);
        lastLocation = currentLocation;
        Camera::SetCameraRotation(currentRotation);
        lastRotation = currentRotation;
    }
}
