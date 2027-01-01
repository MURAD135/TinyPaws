#pragma once
#include <windows.h>
#include "actions.hpp"
namespace paws {
constexpr UINT trayMessage = WM_APP + 1, refresh = WM_APP + 2, stats = WM_APP + 3;
constexpr auto controllerClass = L"TinyPaws.Host.1", petClass = L"TinyPaws.Tabby.1",
               panelClass = L"TinyPaws.Panel.1";
} // namespace paws
