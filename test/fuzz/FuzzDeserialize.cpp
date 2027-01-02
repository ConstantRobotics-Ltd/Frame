#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <vector>
#include "Frame.h"



namespace
{
/// Size of the header of the serialized data, bytes.
constexpr size_t HEADER_SIZE{26U};
/// Position of the width in the serialized data.
constexpr size_t WIDTH_POS{2U};
/// Position of the height in the serialized data.
constexpr size_t HEIGHT_POS{6U};
/// Position of the least significant byte of a number of 4 bytes.
constexpr size_t LAST_BYTE_OFFSET{3U};
/// Number of bits in a byte.
constexpr uint32_t BITS_IN_BYTE{8U};
/// Largest number of pixels of a frame for which the method allocates memory:
/// larger frames make the fuzzing slow.
constexpr uint64_t MAX_PIXELS_NUMBER{1000000U};
/// Largest number of pixels of a frame which the method accepts with any
/// number of bytes. Every pixel format needs at least one byte for a pixel.
constexpr uint64_t PIXELS_NUMBER_LIMIT{268435456U};
/// Largest number of pixels of a larger frame for one byte of the input.
constexpr uint64_t PIXELS_PER_BYTE{1024U};
/// Width and height of the frame before the deserialization.
constexpr int32_t INITIAL_SIDE{2};
/// ID of the frame before the deserialization.
constexpr int32_t INITIAL_FRAME_ID{-7};



/// End the process if a property of the library does not hold: the fuzzing
/// engine saves the input which broke the property.
void require(bool property) noexcept
{
    if (!property)
    {
        std::abort();
    }
}



/// Get a number stored in the data as 4 bytes, the least significant byte
/// first. The 4 bytes from the position must be inside the data.
[[nodiscard]] uint32_t loadNumber(
        const std::vector<uint8_t>& data, size_t pos) noexcept
{
    uint32_t number{0U};
    for (size_t i{pos + LAST_BYTE_OFFSET + 1U}; i > pos; --i)
    {
        number = (number << BITS_IN_BYTE) | static_cast<uint32_t>(data[i - 1U]);
    }
    return number;
}



/// Get the number of the pixels which the header describes. The result is 0 if
/// the header is not complete.
[[nodiscard]] uint64_t getPixelsNumber(
        const std::vector<uint8_t>& data) noexcept
{
    if (data.size() < HEADER_SIZE)
    {
        return uint64_t{0U};
    }
    const uint64_t width{static_cast<uint64_t>(loadNumber(data, WIDTH_POS))};
    const uint64_t height{static_cast<uint64_t>(loadNumber(data, HEIGHT_POS))};
    return width * height;
}



/// Check if the method must refuse the frame, because the input is too short
/// for the memory which the frame needs.
[[nodiscard]] bool isTooShort(const std::vector<uint8_t>& data) noexcept
{
    const uint64_t pixelsNumber{getPixelsNumber(data)};
    const uint64_t dataSize{data.size()};
    return (pixelsNumber > PIXELS_NUMBER_LIMIT) &&
           (pixelsNumber > (dataSize * PIXELS_PER_BYTE));
}



/// Serialize a frame. The buffer has exactly the size which the documentation
/// asks for: a write behind it is found by the sanitizers.
[[nodiscard]] std::vector<uint8_t> serializeFrame(
        const rapidpixel::Frame& frame)
{
    std::vector<uint8_t> data(HEADER_SIZE + static_cast<size_t>(frame.size));
    int32_t size{0};
    frame.serialize(data.data(), size);
    require(static_cast<size_t>(size) == data.size());
    return data;
}
}



/// Fuzz target of Frame::deserialize(...). The input is given to the method as
/// it is. Three properties must hold for every input: a deserialization which
/// fails does not change the frame, a frame which is deserialized is
/// serialized into the same data, and a short input does not make the method
/// allocate the memory of a very large frame.
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    // The method takes the size as int32_t: a larger input is not used. The
    // pointer of an empty input can be nullptr.
    if ((size == 0U) ||
        (size > static_cast<size_t>(std::numeric_limits<int32_t>::max())))
    {
        return 0;
    }
    std::vector<uint8_t> input(size);
    static_cast<void>(std::copy_n(data, size, input.begin()));
    const bool isRefused{isTooShort(input)};
    if ((getPixelsNumber(input) > MAX_PIXELS_NUMBER) && !isRefused)
    {
        return 0;
    }

    rapidpixel::Frame frame{
        INITIAL_SIDE, INITIAL_SIDE, rapidpixel::Fourcc::GRAY};
    frame.frameId = INITIAL_FRAME_ID;
    const rapidpixel::Frame before{frame};

    if (!frame.deserialize(input.data(), static_cast<int32_t>(size)))
    {
        // A deserialization which fails does not change the frame.
        require(frame == before);
        return 0;
    }
    require(!isRefused);

    // The serialized data is the input. A frame which has the memory gets the
    // same content.
    require(serializeFrame(frame) == input);
    rapidpixel::Frame copy{frame};
    require(copy.deserialize(input.data(), static_cast<int32_t>(size)));
    require(copy == frame);

    return 0;
}
