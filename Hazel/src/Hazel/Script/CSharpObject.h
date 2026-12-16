#pragma once

#include <string_view>

namespace Hazel {

	class ScriptEngine;

	// One TypeScript instance. The name stays so existing scene components keep compiling.
	class CSharpObject
	{
	public:
		void Invoke(std::string_view methodName);
		void Invoke(std::string_view methodName, float argument);
		bool IsValid() const { return m_Handle != nullptr; }

	private:
		void* m_Handle = nullptr;
		friend class ScriptEngine;
	};

}
