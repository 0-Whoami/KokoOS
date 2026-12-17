#include <os/app.hpp>
#include <cstdint>

extern "C" int sdk_cpp_consumer(void)
{
    os::SpscQueue<std::uint32_t, 4u> queue;
    std::uint32_t                   value = 0u;
    return queue.push(42u) && queue.pop(value) && value == 42u ? 0 : 1;
}
