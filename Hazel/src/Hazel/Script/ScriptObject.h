#pragma once

#include <string_view>

namespace Hazel {

	class ScriptEngine;

	class ScriptObject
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
