#pragma once

#include "Core/Engine/Engine.hpp"
#include "Core/NamePool/FName.hpp"

#include <cstdint>
#include <string>

class FFieldClass
{
public:
	FFieldClass() = default;

	FFieldClass(Engine* engine, const uint64_t address) : engine(engine), address(address) {}

	[[nodiscard]] uint64_t Address() const { return address; }

	explicit operator bool() const { return engine && address; }

	[[nodiscard]] FName Name() const;

	[[nodiscard]] std::string NameString() const;

	[[nodiscard]] uint64_t Id() const;

	[[nodiscard]] uint64_t CastFlags() const;

	[[nodiscard]] FFieldClass SuperClass() const;

private:
	Engine* engine = nullptr;
	uint64_t address = 0;
};
