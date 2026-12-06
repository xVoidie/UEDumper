#pragma once

#include "Core/Properties/FFieldClass.hpp"

class FField
{
public:
	FField() = default;

	FField(Engine* engine, const uint64_t address) : engine(engine), address(address) {}

	[[nodiscard]] uint64_t Address() const { return address; }

	[[nodiscard]] Engine* GetEngine() const { return engine; }

	explicit operator bool() const { return engine && address; }

	[[nodiscard]] FFieldClass Class() const;

	[[nodiscard]] FField Next() const;

	[[nodiscard]] uint64_t Owner() const;

	[[nodiscard]] uint32_t Flags() const;

	[[nodiscard]] FName Name() const;

	[[nodiscard]] std::string NameString() const;

private:
	Engine* engine = nullptr;
	uint64_t address = 0;
};
