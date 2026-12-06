#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

struct Module
{
	std::string name;
	std::string path;
	uint64_t baseAddress = 0;
	uint64_t size = 0;
};

struct RunningProcess
{
	uint32_t processId = 0;
	std::string name;
	int threadCount = 0;
	std::string mainThreadName;
};

enum class AttachError
{
	NotFound,
	AccessDenied,
	NoMainModule,
};

class Process
{
public:
	static std::vector<RunningProcess> list();

	static uint32_t find(const std::string& processName);

	static std::expected<Process, AttachError> attach(uint32_t processId);

	static const char* describe(AttachError error);

	Process(Process&& other) noexcept;

	Process& operator=(Process&& other) noexcept;

	Process(const Process&) = delete;

	Process& operator=(const Process&) = delete;

	~Process();

	uint32_t id() const { return processId; }

	const std::string& name() const { return processName; }

	const Module& mainModule() const { return mainImage; }

	bool isInsideMainModule(uint64_t address) const;

	std::vector<Module> modules() const;

	bool read(uint64_t address, void* buffer, size_t size) const;

	bool write(uint64_t address, const void* buffer, size_t size) const;

	template <typename T>
	T read(const uint64_t address) const
	{
		T value{};
		read(address, &value, sizeof(T));

		return value;
	}

	template <typename T>
	bool write(const uint64_t address, const T& value) const
	{
		return write(address, &value, sizeof(T));
	}

private:
	Process() = default;

	void close();

	uint64_t readImageSize(uint64_t imageBase) const;

	uint32_t processId = 0;
	std::string processName;
	Module mainImage;
	intptr_t handle = -1;
};
