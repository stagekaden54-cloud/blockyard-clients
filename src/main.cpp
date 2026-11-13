#include "blockyard/application.hpp"

int WINAPI wWinMain(
    HINSTANCE instance,
    HINSTANCE,
    PWSTR,
    int showCommand
) {
    blockyard::Application application;
    return application.run(instance, showCommand);
}
