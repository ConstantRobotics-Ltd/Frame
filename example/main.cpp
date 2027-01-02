#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <vector>
#include "Frame.h"



namespace
{
/// Width of the frame in the example, pixels.
constexpr int32_t FRAME_WIDTH{640};
/// Height of the frame in the example, pixels.
constexpr int32_t FRAME_HEIGHT{480};
/// ID of the frame in the example.
constexpr int32_t FRAME_ID{10};
/// Brightness of all pixels of the frame in the example.
constexpr uint8_t BRIGHTNESS{128U};
/// Position of the first pixel in the data of a frame.
constexpr size_t FIRST_PIXEL{0U};
/// Size of the header of the serialized data, bytes.
constexpr size_t HEADER_SIZE{26U};



/// Print the attributes of a frame.
void printFrame(const char* name, const rapidpixel::Frame& frame)
{
    std::cout << name << ": " << frame.width << "x" << frame.height
              << ", data size " << frame.size << " bytes, frame ID "
              << frame.frameId << std::endl;
}



/// Run the example. Returns true if all calls of the library succeeded.
[[nodiscard]] bool runExample()
{
    std::cout << "Frame v" << rapidpixel::Frame::getVersion() << std::endl;

    // A new frame with memory for the pixels. All bytes are 0.
    using rapidpixel::Fourcc;
    rapidpixel::Frame frame{FRAME_WIDTH, FRAME_HEIGHT, Fourcc::GRAY};
    if (frame.data == nullptr)
    {
        std::cerr << "The frame is empty" << std::endl;
        return false;
    }
    frame.frameId = FRAME_ID;
    printFrame("Frame", frame);

    // A copy has memory of its own: it does not change with the frame.
    const rapidpixel::Frame copy{frame};

    // A clone uses the memory of the frame.
    rapidpixel::Frame clone{};
    frame.cloneTo(clone);

    // Write the pixels: the size field is the number of the bytes.
    const size_t dataSize{static_cast<size_t>(frame.size)};
    for (size_t i{0U}; i < dataSize; ++i)
    {
        frame.data[i] = BRIGHTNESS;
    }
    std::cout << "First pixel of the copy: "
              << static_cast<uint32_t>(copy.data[FIRST_PIXEL])
              << ", of the clone: "
              << static_cast<uint32_t>(clone.data[FIRST_PIXEL]) << std::endl;

    // Serialize the frame. The buffer needs 26 bytes more than the data.
    std::vector<uint8_t> buffer(dataSize + HEADER_SIZE);
    int32_t serializedSize{0};
    frame.serialize(buffer.data(), serializedSize);
    std::cout << "Serialized data size: " << serializedSize << " bytes"
              << std::endl;

    // Deserialize the frame into another object.
    rapidpixel::Frame deserialized{};
    if (!deserialized.deserialize(buffer.data(), serializedSize))
    {
        std::cerr << "Can't deserialize the frame" << std::endl;
        return false;
    }
    printFrame("Deserialized frame", deserialized);
    std::cout << "The frames are "
              << ((frame == deserialized) ? "equal" : "different")
              << std::endl;

    // Data which is not valid is rejected.
    buffer.front() = 0U;
    if (deserialized.deserialize(buffer.data(), serializedSize))
    {
        std::cerr << "Not valid data was accepted" << std::endl;
        return false;
    }

    return true;
}



/// Run the application and report an exception. Returns true if the example
/// finished without an error.
[[nodiscard]] bool run()
{
    bool result{false};
    try
    {
        result = runExample();
    }
    catch (const std::exception& error)
    {
        std::cerr << "Exception: " << error.what() << std::endl;
    }
    return result;
}
}



int main()
{
    // No exception leaves main(): an error is reported by the exit code.
    try
    {
        return run() ? 0 : 1;
    }
    catch (...)
    {
        return 1;
    }
}
