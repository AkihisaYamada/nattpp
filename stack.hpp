#include<stack>

template<typename T>
class Stack {
	std::stack<T> _stack;
public:
	void push( T&& val ) & {
		_stack.emplace(std::move(val));
	}
	void push( T const& val ) & {
		_stack.emplace(val);
	}
	T pop() & {
		T ret = std::move(_stack.top());
		_stack.pop();
		return ret;
	}
	size_t size() {
		return _stack.size();
	}
};