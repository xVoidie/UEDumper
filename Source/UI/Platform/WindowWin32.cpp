#include "UI/Platform/Window.hpp"

#include "UI/Theme.hpp"

#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

#include <windows.h>
#include <commdlg.h>
#include <d3d11.h>
#include <shellapi.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace
{
	ID3D11Device* device = nullptr;
	ID3D11DeviceContext* deviceContext = nullptr;
	IDXGISwapChain* swapChain = nullptr;
	ID3D11RenderTargetView* renderTargetView = nullptr;
	HWND windowHandle = nullptr;
	WNDCLASSEXW windowClass{};
	ImVec2 windowSize{};

	constexpr float clearColor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

	std::wstring toWide(const std::string& text)
	{
		const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);

		std::wstring result(length > 0 ? length - 1 : 0, L'\0');

		if (length > 1)
			MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, result.data(), length);

		return result;
	}

	void createRenderTarget()
	{
		ID3D11Texture2D* backBuffer = nullptr;
		swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
		device->CreateRenderTargetView(backBuffer, nullptr, &renderTargetView);
		backBuffer->Release();
	}

	void cleanupRenderTarget()
	{
		if (renderTargetView)
		{
			renderTargetView->Release();
			renderTargetView = nullptr;
		}
	}

	void cleanupDevice()
	{
		cleanupRenderTarget();

		if (swapChain)
		{
			swapChain->Release();
			swapChain = nullptr;
		}

		if (deviceContext)
		{
			deviceContext->Release();
			deviceContext = nullptr;
		}

		if (device)
		{
			device->Release();
			device = nullptr;
		}
	}

	bool createDevice(const HWND window)
	{
		DXGI_SWAP_CHAIN_DESC description{};
		description.BufferCount = 2;
		description.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		description.BufferDesc.RefreshRate.Numerator = 144;
		description.BufferDesc.RefreshRate.Denominator = 1;
		description.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
		description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
		description.OutputWindow = window;
		description.SampleDesc.Count = 1;
		description.Windowed = TRUE;
		description.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

		constexpr D3D_FEATURE_LEVEL featureLevels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
		D3D_FEATURE_LEVEL featureLevel;

		const HRESULT result = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, featureLevels, 2, D3D11_SDK_VERSION, &description, &swapChain, &device, &featureLevel, &deviceContext);
		if (result != S_OK)
			return false;

		createRenderTarget();
		return true;
	}

	LRESULT WINAPI windowProcedure(const HWND window, const UINT message, const WPARAM wParam, const LPARAM lParam)
	{
		if (ImGui_ImplWin32_WndProcHandler(window, message, wParam, lParam))
			return true;

		switch (message)
		{
		case WM_SIZE:
			if (device && wParam != SIZE_MINIMIZED)
			{
				cleanupRenderTarget();
				swapChain->ResizeBuffers(0, LOWORD(lParam), HIWORD(lParam), DXGI_FORMAT_UNKNOWN, 0);
				createRenderTarget();
				windowSize = ImVec2(LOWORD(lParam), HIWORD(lParam));
			}

			return 0;

		case WM_SYSCOMMAND:
			if ((wParam & 0xfff0) == SC_KEYMENU)
				return 0;

			break;

		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;
		}

		return DefWindowProcW(window, message, wParam, lParam);
	}
}

bool Window::create(const char* title, const int width, const int height)
{
	if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
		return false;

	const std::wstring wideTitle = toWide(title);

	windowClass = { sizeof(WNDCLASSEXW), CS_CLASSDC, windowProcedure, 0, 0, GetModuleHandleW(nullptr), nullptr, nullptr, nullptr, nullptr, L"UEDumper", nullptr };
	windowClass.hIcon = LoadIconW(windowClass.hInstance, MAKEINTRESOURCEW(1));
	windowClass.hIconSm = windowClass.hIcon;
	RegisterClassExW(&windowClass);

	windowHandle = CreateWindowW(windowClass.lpszClassName, wideTitle.c_str(), WS_OVERLAPPEDWINDOW, 100, 100, width, height, nullptr, nullptr, windowClass.hInstance, nullptr);
	windowSize = ImVec2(static_cast<float>(width), static_cast<float>(height));

	if (!createDevice(windowHandle))
	{
		cleanupDevice();
		UnregisterClassW(windowClass.lpszClassName, windowClass.hInstance);
		return false;
	}

	ShowWindow(windowHandle, SW_SHOWDEFAULT);
	UpdateWindow(windowHandle);

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	Theme::initialize();

	ImGui_ImplWin32_Init(windowHandle);
	ImGui_ImplDX11_Init(device, deviceContext);

	return true;
}

void Window::pollEvents(bool& done)
{
	MSG message;

	while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
	{
		TranslateMessage(&message);
		DispatchMessageW(&message);

		if (message.message == WM_QUIT)
			done = true;
	}
}

void Window::beginFrame()
{
	ImGui_ImplDX11_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();
}

void Window::endFrame(const bool vsync)
{
	ImGui::Render();

	deviceContext->OMSetRenderTargets(1, &renderTargetView, nullptr);
	deviceContext->ClearRenderTargetView(renderTargetView, clearColor);
	ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

	swapChain->Present(vsync ? 1 : 0, 0);
}

void Window::shutdown()
{
	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();

	cleanupDevice();
	DestroyWindow(windowHandle);
	UnregisterClassW(windowClass.lpszClassName, windowClass.hInstance);
}

ImVec2 Window::getSize()
{
	return windowSize;
}

ImTextureID Window::createTexture(const uint8_t* rgbaPixels, const int width, const int height)
{
	D3D11_TEXTURE2D_DESC textureDescription{};
	textureDescription.Width = width;
	textureDescription.Height = height;
	textureDescription.MipLevels = 1;
	textureDescription.ArraySize = 1;
	textureDescription.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	textureDescription.SampleDesc.Count = 1;
	textureDescription.Usage = D3D11_USAGE_DEFAULT;
	textureDescription.BindFlags = D3D11_BIND_SHADER_RESOURCE;

	D3D11_SUBRESOURCE_DATA pixelData{};
	pixelData.pSysMem = rgbaPixels;
	pixelData.SysMemPitch = width * 4;

	ID3D11Texture2D* texture = nullptr;
	if (FAILED(device->CreateTexture2D(&textureDescription, &pixelData, &texture)))
		return ImTextureID_Invalid;

	D3D11_SHADER_RESOURCE_VIEW_DESC viewDescription{};
	viewDescription.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	viewDescription.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	viewDescription.Texture2D.MipLevels = 1;

	ID3D11ShaderResourceView* view = nullptr;
	device->CreateShaderResourceView(texture, &viewDescription, &view);
	texture->Release();

	return reinterpret_cast<ImTextureID>(view);
}

void Window::setIcon(const uint8_t*, int, int)
{
}

void Window::openUrl(const std::string& url)
{
	ShellExecuteW(nullptr, L"open", toWide(url).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void Window::openFileDialog(const char* filterName, const char* extension, const FileDialogCallback onClosed)
{
	const std::wstring wideExtension = toWide(extension);
	const std::wstring pattern = L"*." + wideExtension;

	std::wstring filter = toWide(filterName) + L" (" + pattern + L")";
	filter.push_back(L'\0');
	filter += pattern;
	filter.push_back(L'\0');

	wchar_t fileName[MAX_PATH] = { 0 };

	OPENFILENAMEW options{};
	options.lStructSize = sizeof(options);
	options.hwndOwner = windowHandle;
	options.lpstrFilter = filter.c_str();
	options.lpstrFile = fileName;
	options.nMaxFile = MAX_PATH;
	options.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
	options.lpstrDefExt = wideExtension.c_str();

	if (GetOpenFileNameW(&options))
		onClosed(std::filesystem::path(fileName));
	else
		onClosed(std::nullopt);
}
