#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <limits>
#include <string>
#include <type_traits>
#include <vector>
#include "Frame.h"
#include "FrameVersion.h"



namespace
{
/// Largest value of the fields of a frame.
constexpr int32_t MAX_INT{std::numeric_limits<int32_t>::max()};
/// Smallest value of the fields of a frame.
constexpr int32_t MIN_INT{std::numeric_limits<int32_t>::min()};

/// Size of the header of the serialized data, bytes.
constexpr int32_t HEADER_SIZE{26};
/// Position of the first byte of the version of the format in the data.
constexpr size_t MAJOR_POS{0U};
/// Position of the second byte of the version of the format in the data.
constexpr size_t MINOR_POS{1U};
/// Position of the width in the serialized data.
constexpr size_t WIDTH_POS{2U};
/// Position of the height in the serialized data.
constexpr size_t HEIGHT_POS{6U};
/// Position of the FOURCC code in the serialized data.
constexpr size_t FOURCC_POS{10U};
/// Position of the data size in the serialized data.
constexpr size_t SIZE_POS{14U};
/// Position of the frame ID in the serialized data.
constexpr size_t FRAME_ID_POS{18U};
/// Position of the source ID in the serialized data.
constexpr size_t SOURCE_ID_POS{22U};
/// Number of bits in a byte.
constexpr uint32_t BITS_IN_BYTE{8U};
/// Number of different values of a byte.
constexpr uint32_t BYTE_VALUES_NUMBER{256U};
/// Bits of one byte in a 32-bit value.
constexpr uint32_t BYTE_MASK{0xFFU};

/// Width and height of a small frame, pixels.
constexpr int32_t SMALL_SIDE{8};
/// Data size of a small frame in the pixel format GRAY, bytes.
constexpr int32_t SMALL_SIZE{64};
/// Data size of a frame of 4 x 4 pixels in the pixel format GRAY, bytes.
constexpr size_t TINY_SIZE{16U};
/// Width of a large frame, pixels.
constexpr int32_t LARGE_WIDTH{640};
/// Height of a large frame, pixels.
constexpr int32_t LARGE_HEIGHT{480};
/// Width of a frame whose sides are odd, pixels.
constexpr int32_t ODD_WIDTH{3};
/// Height of a frame whose sides are odd, pixels.
constexpr int32_t ODD_HEIGHT{5};
/// ID of a frame.
constexpr int32_t FRAME_ID{21};
/// ID of a video source.
constexpr int32_t SOURCE_ID{-22};
/// Number of the first byte of test data which is different from the test
/// data with the first byte 0.
constexpr size_t OTHER_DATA{100U};

/// Byte used to fill buffers: a changed byte shows a write.
constexpr uint8_t FILL_BYTE{0xCCU};
/// Value of the output size before a call: the call must change it.
constexpr int32_t SIZE_BEFORE_CALL{123};
/// FOURCC code which the library does not know.
constexpr int32_t UNKNOWN_FOURCC{0x12345678};

/// Multiplier of the hash which gives the bytes of the test data.
constexpr uint32_t HASH_MULTIPLIER{2654435761U};
/// Shift which takes the most significant byte of the hash.
constexpr uint32_t HASH_SHIFT{24U};
/// Start value of the test random generator.
constexpr uint32_t RANDOM_SEED{20240915U};
/// Multiplier of the test random generator.
constexpr uint32_t RANDOM_MULTIPLIER{1664525U};
/// Increment of the test random generator.
constexpr uint32_t RANDOM_INCREMENT{1013904223U};
/// Number of the low bits of the generator state which are not used: their
/// period is short.
constexpr uint32_t RANDOM_DROPPED_BITS{8U};
/// Number of damaged data samples in the damaged data test.
constexpr int32_t DAMAGED_SAMPLES_NUMBER{20000};
/// Number of the different small values of a field in the damaged data test:
/// from -4 to 27.
constexpr uint32_t SMALL_NUMBERS_NUMBER{32U};
/// Number of the different first bytes of the data in the damaged data test.
constexpr uint32_t FIRST_BYTES_NUMBER{1000U};
/// Largest number of pixels of a frame in the damaged data test: the memory
/// of a frame is allocated for the width and the height of the header.
constexpr int64_t MAX_DAMAGED_PIXELS{100000};

/// Number of the pixel formats of the library.
constexpr size_t FORMATS_NUMBER{13U};
/// All pixel formats of the library.
constexpr std::array<rapidpixel::Fourcc, FORMATS_NUMBER> FORMATS{
    {rapidpixel::Fourcc::RGB24, rapidpixel::Fourcc::BGR24,
     rapidpixel::Fourcc::YUYV, rapidpixel::Fourcc::UYVY,
     rapidpixel::Fourcc::GRAY, rapidpixel::Fourcc::YUV24,
     rapidpixel::Fourcc::NV12, rapidpixel::Fourcc::NV21,
     rapidpixel::Fourcc::YU12, rapidpixel::Fourcc::YV12,
     rapidpixel::Fourcc::JPEG, rapidpixel::Fourcc::H264,
     rapidpixel::Fourcc::HEVC}};



/// Width and height of a frame.
struct FrameSize
{
    /// Width, pixels.
    int32_t width{0};
    /// Height, pixels.
    int32_t height{0};
};



/// Fields of a frame without the pointer to the data.
struct Attributes
{
    /// Width, pixels.
    int32_t width{0};
    /// Height, pixels.
    int32_t height{0};
    /// Pixel format.
    rapidpixel::Fourcc fourcc{rapidpixel::Fourcc::YUV24};
    /// Data size, bytes.
    int32_t size{0};
    /// ID of the frame.
    int32_t frameId{0};
    /// ID of the video source.
    int32_t sourceId{0};
};



/// Deterministic random generator of the tests: the results must be
/// reproducible on all platforms.
class TestRandom
{
public:

    /// Get next random number.
    [[nodiscard]] uint32_t nextNumber() noexcept
    {
        m_state = (m_state * RANDOM_MULTIPLIER) + RANDOM_INCREMENT;
        return m_state;
    }

    /// Get next random number in [0, limit). The limit must not be 0.
    [[nodiscard]] uint32_t nextNumber(uint32_t limit) noexcept
    {
        return (nextNumber() >> RANDOM_DROPPED_BITS) % limit;
    }

private:

    /// State of the generator.
    uint32_t m_state{RANDOM_SEED};
};



/// Copy the bytes of a value into a value of another type of the same size:
/// the conversion between a signed number and its bits. It is the only
/// function of the test application with reinterpret_cast: a pointer to
/// std::byte may point to the bytes of any object.
template <class To, class From>
[[nodiscard]] To bitCast(const From& value) noexcept
{
    static_assert(sizeof(To) == sizeof(From), "sizes must be equal");
    static_assert(std::is_trivially_copyable_v<From>,
                  "source type must be trivially copyable");
    static_assert(std::is_trivially_copyable_v<To>,
                  "result type must be trivially copyable");
    To result{};
    const std::byte* const source{reinterpret_cast<const std::byte*>(&value)};
    std::byte* const target{reinterpret_cast<std::byte*>(&result)};
    static_cast<void>(std::copy_n(source, sizeof(To), target));
    return result;
}



/// Get a byte of the test data: a hash of its number gives bytes without a
/// short period.
[[nodiscard]] uint8_t testByte(size_t number) noexcept
{
    // The numbers of the tests are small: they fit in uint32_t.
    const uint32_t hash{static_cast<uint32_t>(number) * HASH_MULTIPLIER};
    return static_cast<uint8_t>(hash >> HASH_SHIFT);
}



/// Make test data of the size. The first byte of the data has the number
/// first.
[[nodiscard]] std::vector<uint8_t> makeData(size_t size, size_t first = 0U)
{
    std::vector<uint8_t> data(size);
    for (size_t i{0U}; i < size; ++i)
    {
        data[i] = testByte(first + i);
    }
    return data;
}



/// Fill the data of a frame with the test data. The first byte has the
/// number first. The data size of the frame must not be negative.
void fillData(rapidpixel::Frame& frame, size_t first = 0U) noexcept
{
    const size_t size{static_cast<size_t>(frame.size)};
    for (size_t i{0U}; i < size; ++i)
    {
        frame.data[i] = testByte(first + i);
    }
}



/// Get the frame sizes of the tests: also odd ones and frames with one line.
[[nodiscard]] std::vector<FrameSize> makeSizes()
{
    const std::vector<FrameSize> sizes{
        {1, 1}, {1, 7}, {3, 5}, {17, 9}, {2, 2}, {640, 1}, {33, 32}};
    return sizes;
}



/// Get the size of the data of a frame in the pixel format, bytes.
[[nodiscard]] int32_t expectedSize(
        rapidpixel::Fourcc fourcc, const FrameSize& frameSize) noexcept
{
    using rapidpixel::Fourcc;
    const int32_t pixels{frameSize.width * frameSize.height};
    int32_t size{0};
    switch (fourcc)
    {
    case Fourcc::RGB24:
    case Fourcc::BGR24:
    case Fourcc::YUV24:
        size = pixels * 3;
        break;

    case Fourcc::NV12:
    case Fourcc::NV21:
    case Fourcc::YU12:
    case Fourcc::YV12:
        // The number of the lines with chroma is rounded down.
        size = pixels + (frameSize.width * (frameSize.height / 2));
        break;

    case Fourcc::YUYV:
    case Fourcc::UYVY:
        size = pixels * 2;
        break;

    case Fourcc::GRAY:
        size = pixels;
        break;

    default:
        // Compressed data: four bytes for a pixel.
        size = pixels * 4;
        break;
    }
    return size;
}



/// Get the attributes of a frame.
[[nodiscard]] Attributes readAttributes(
        const rapidpixel::Frame& frame) noexcept
{
    return Attributes{frame.width, frame.height, frame.fourcc,
                      frame.size, frame.frameId, frame.sourceId};
}



/// Get the first bytes of the memory of a frame. The memory must have these
/// bytes.
[[nodiscard]] std::vector<uint8_t> readData(
        const rapidpixel::Frame& frame, size_t size)
{
    std::vector<uint8_t> data(size);
    static_cast<void>(std::copy_n(frame.data, size, data.begin()));
    return data;
}



/// Print a failed check and return false.
[[nodiscard]] bool fail(const std::string& message)
{
    std::cout << message << std::endl;
    return false;
}



/// Print the attributes of a frame in one line.
void printAttributes(const char* title, const Attributes& attributes)
{
    std::cout << title << attributes.width << "x" << attributes.height
              << ", format " << static_cast<int32_t>(attributes.fourcc)
              << ", size " << attributes.size << ", frame ID "
              << attributes.frameId << ", source ID " << attributes.sourceId
              << std::endl;
}



/// Check the attributes of a frame. A difference is printed.
[[nodiscard]] bool checkAttributes(
        const rapidpixel::Frame& frame, const Attributes& expected,
        const char* text)
{
    const Attributes found{readAttributes(frame)};
    const bool isEqual{
        (found.width == expected.width) &&
        (found.height == expected.height) &&
        (found.fourcc == expected.fourcc) &&
        (found.size == expected.size) &&
        (found.frameId == expected.frameId) &&
        (found.sourceId == expected.sourceId)};
    if (!isEqual)
    {
        std::cout << text << ": wrong attributes" << std::endl;
        printAttributes("  expected: ", expected);
        printAttributes("  found:    ", found);
    }
    return isEqual;
}



/// Check the first bytes of the memory of a frame: all bytes of the expected
/// data are compared. The first difference is printed. The memory of the
/// frame must not be smaller than the expected data.
[[nodiscard]] bool checkData(
        const rapidpixel::Frame& frame, const std::vector<uint8_t>& expected,
        const char* text)
{
    if (frame.data == nullptr)
    {
        std::cout << text << ": the frame has no memory" << std::endl;
        return false;
    }
    const size_t size{expected.size()};
    for (size_t i{0U}; i < size; ++i)
    {
        if (frame.data[i] != expected[i])
        {
            std::cout << text << ": byte " << i << " is "
                      << static_cast<uint32_t>(frame.data[i])
                      << ", expected "
                      << static_cast<uint32_t>(expected[i]) << std::endl;
            return false;
        }
    }
    return true;
}



/// Check that a frame has no memory and that its other fields have the
/// values of an empty frame. The pixel format is given: some operations keep
/// it.
[[nodiscard]] bool checkEmpty(
        const rapidpixel::Frame& frame, rapidpixel::Fourcc fourcc,
        const char* text)
{
    if (frame.data != nullptr)
    {
        std::cout << text << ": the frame has memory" << std::endl;
        return false;
    }
    return checkAttributes(frame, Attributes{0, 0, fourcc, 0, 0, 0}, text);
}



/// Serialize a frame into a buffer which has exactly the size that the
/// documentation asks for: a write behind it is found by the sanitizers.
/// Returns empty data if the method gives another size.
[[nodiscard]] std::vector<uint8_t> serializeFrame(
        const rapidpixel::Frame& frame)
{
    const int32_t expected{HEADER_SIZE + std::max(frame.size, 0)};
    std::vector<uint8_t> data(static_cast<size_t>(expected), FILL_BYTE);
    int32_t size{SIZE_BEFORE_CALL};
    frame.serialize(data.data(), size);
    if (size != expected)
    {
        std::cout << "The size of the serialized data is " << size
                  << ", expected " << expected << std::endl;
        data.clear();
    }
    return data;
}



/// Deserialize a frame from a copy of the data which has exactly its size: a
/// read behind it is found by the sanitizers.
[[nodiscard]] bool deserializeFrame(
        rapidpixel::Frame& frame, const std::vector<uint8_t>& data)
{
    std::vector<uint8_t> copy{data};
    // The data of the tests is small: its size fits in int32_t.
    return frame.deserialize(copy.data(), static_cast<int32_t>(copy.size()));
}



/// Store a number in the serialized data: 4 bytes, the least significant
/// byte first. The 4 bytes from the position must be inside the data.
void storeNumber(std::vector<uint8_t>& data, size_t pos, int32_t number)
        noexcept
{
    uint32_t bits{bitCast<uint32_t>(number)};
    for (size_t i{0U}; i < sizeof(bits); ++i)
    {
        data[pos + i] = static_cast<uint8_t>(bits & BYTE_MASK);
        bits >>= BITS_IN_BYTE;
    }
}



/// Get a number from the serialized data. The 4 bytes from the position must
/// be inside the data.
[[nodiscard]] int32_t loadNumber(
        const std::vector<uint8_t>& data, size_t pos) noexcept
{
    uint32_t bits{0U};
    for (size_t i{sizeof(bits)}; i > 0U; --i)
    {
        bits = (bits << BITS_IN_BYTE) |
               static_cast<uint32_t>(data[(pos + i) - 1U]);
    }
    return bitCast<int32_t>(bits);
}



/// Make the serialized data of a known frame: 2 x 2 pixels, GRAY, 4 bytes of
/// data, the frame ID is 3, the source ID is -4. The bytes are written by
/// hand: a change of the format fails the tests.
[[nodiscard]] std::vector<uint8_t> makeKnownData()
{
    const std::vector<uint8_t> data{
        0x05U, 0x00U,
        0x02U, 0x00U, 0x00U, 0x00U,
        0x02U, 0x00U, 0x00U, 0x00U,
        0x47U, 0x52U, 0x41U, 0x59U,
        0x04U, 0x00U, 0x00U, 0x00U,
        0x03U, 0x00U, 0x00U, 0x00U,
        0xFCU, 0xFFU, 0xFFU, 0xFFU,
        0x0AU, 0x0BU, 0x0CU, 0x0DU};
    return data;
}



/// Run one test and print the result.
[[nodiscard]] bool runTest(const char* title, bool (*test)())
{
    std::cout << title << ":" << std::endl;
    const bool passed{test()};
    std::cout << (passed ? "OK" : "ERROR") << std::endl << std::endl;
    return passed;
}



/// Check the attributes and the first bytes of the memory of a frame.
[[nodiscard]] bool checkFrame(
        const rapidpixel::Frame& frame, const Attributes& expected,
        const std::vector<uint8_t>& data, const char* text)
{
    if (!checkAttributes(frame, expected, text))
    {
        return false;
    }
    return checkData(frame, data, text);
}



/// Let an empty frame use the data of the test: the frame does not own it.
/// The frame is not returned from the function, because a copy of it would
/// own its data.
void setView(
        rapidpixel::Frame& frame, const Attributes& attributes,
        uint8_t* data) noexcept
{
    frame.width = attributes.width;
    frame.height = attributes.height;
    frame.fourcc = attributes.fourcc;
    frame.size = attributes.size;
    frame.frameId = attributes.frameId;
    frame.sourceId = attributes.sourceId;
    frame.data = data;
}



/// Make the content of the memory of a frame: the data and zeros behind it.
/// The memory must not be smaller than the data.
[[nodiscard]] std::vector<uint8_t> makeMemory(
        const std::vector<uint8_t>& data, size_t memorySize)
{
    std::vector<uint8_t> memory{data};
    memory.resize(memorySize);
    return memory;
}



/// Version test: the string of the class is made of the version numbers.
[[nodiscard]] bool versionTest()
{
    const std::string expected{
        std::to_string(FRAME_MAJOR_VERSION) + "." +
        std::to_string(FRAME_MINOR_VERSION) + "." +
        std::to_string(FRAME_PATCH_VERSION)};
    const std::string version{rapidpixel::Frame::getVersion()};
    std::cout << "Version: " << version << std::endl;
    if (version != expected)
    {
        return fail("The version must be " + expected);
    }
    return true;
}



/// FOURCC test: the values of the codes are a part of the interface and of
/// the serialized data. The macro makes the same codes from the characters.
[[nodiscard]] bool fourccTest()
{
    const std::array<uint32_t, FORMATS_NUMBER> expected{
        {0x33424752U, 0x33524742U, 0x56595559U, 0x59565955U, 0x59415247U,
         0x33565559U, 0x3231564EU, 0x3132564EU, 0x32315559U, 0x32315659U,
         0x4745504AU, 0x34363248U, 0x43564548U}};
    const std::array<uint32_t, FORMATS_NUMBER> macroCodes{
        {MAKE_FOURCC_CODE('R', 'G', 'B', '3'),
         MAKE_FOURCC_CODE('B', 'G', 'R', '3'),
         MAKE_FOURCC_CODE('Y', 'U', 'Y', 'V'),
         MAKE_FOURCC_CODE('U', 'Y', 'V', 'Y'),
         MAKE_FOURCC_CODE('G', 'R', 'A', 'Y'),
         MAKE_FOURCC_CODE('Y', 'U', 'V', '3'),
         MAKE_FOURCC_CODE('N', 'V', '1', '2'),
         MAKE_FOURCC_CODE('N', 'V', '2', '1'),
         MAKE_FOURCC_CODE('Y', 'U', '1', '2'),
         MAKE_FOURCC_CODE('Y', 'V', '1', '2'),
         MAKE_FOURCC_CODE('J', 'P', 'E', 'G'),
         MAKE_FOURCC_CODE('H', '2', '6', '4'),
         MAKE_FOURCC_CODE('H', 'E', 'V', 'C')}};
    for (size_t i{0U}; i < FORMATS_NUMBER; ++i)
    {
        const uint32_t code{static_cast<uint32_t>(FORMATS[i])};
        if ((code != expected[i]) || (macroCodes[i] != expected[i]))
        {
            std::cout << "Code " << i << " is " << code
                      << ", code of the macro is " << macroCodes[i]
                      << ", expected " << expected[i] << std::endl;
            return false;
        }
    }
    return true;
}



/// Default constructor test: the frame is empty.
[[nodiscard]] bool defaultConstructorTest()
{
    const rapidpixel::Frame frame{};
    return checkEmpty(frame, rapidpixel::Fourcc::YUV24, "New frame");
}



/// Constructor test: a frame of every pixel format has the size of the data
/// which the documentation gives, and its memory is filled with zeros.
[[nodiscard]] bool constructorTest()
{
    for (const rapidpixel::Fourcc fourcc : FORMATS)
    {
        for (const FrameSize& size : makeSizes())
        {
            const int32_t dataSize{expectedSize(fourcc, size)};
            const rapidpixel::Frame frame{size.width, size.height, fourcc};
            const Attributes expected{
                size.width, size.height, fourcc, dataSize, 0, 0};
            const std::vector<uint8_t> zeros(static_cast<size_t>(dataSize));
            if (!checkFrame(frame, expected, zeros, "New frame"))
            {
                return false;
            }
        }
    }
    return true;
}



/// Constructor with data test: the data is copied. If it is smaller than the
/// pixel format needs, the rest of the memory is filled with zeros.
[[nodiscard]] bool constructorDataTest()
{
    // Data of the size of the pixel format.
    for (const rapidpixel::Fourcc fourcc : FORMATS)
    {
        for (const FrameSize& size : makeSizes())
        {
            const int32_t dataSize{expectedSize(fourcc, size)};
            std::vector<uint8_t> data{makeData(static_cast<size_t>(dataSize))};
            const rapidpixel::Frame frame{
                size.width, size.height, fourcc, dataSize, data.data()};
            const Attributes expected{
                size.width, size.height, fourcc, dataSize, 0, 0};
            if (!checkFrame(frame, expected, data, "Frame with data"))
            {
                return false;
            }
        }
    }

    // Data of every size up to the size of the pixel format. The data size
    // of the frame is the size of the data.
    constexpr size_t MEMORY_SIZE{static_cast<size_t>(SMALL_SIZE)};
    for (size_t size{0U}; size <= MEMORY_SIZE; ++size)
    {
        std::vector<uint8_t> data{makeData(size)};
        // One more byte: the pointer to the data is never nullptr.
        data.push_back(FILL_BYTE);
        const int32_t dataSize{static_cast<int32_t>(size)};
        const rapidpixel::Frame frame{SMALL_SIDE, SMALL_SIDE,
                                      rapidpixel::Fourcc::GRAY, dataSize,
                                      data.data()};
        const Attributes expected{
            SMALL_SIDE, SMALL_SIDE, rapidpixel::Fourcc::GRAY, dataSize, 0, 0};
        data.pop_back();
        if (!checkFrame(frame, expected, makeMemory(data, MEMORY_SIZE),
                        "Frame with less data"))
        {
            return false;
        }
        if (frame.data == data.data())
        {
            return fail("The frame uses the data of the caller");
        }
    }

    return true;
}



/// Constructor with ignored data test: data which is nullptr or has a size
/// that is not valid is not used, the frame is filled with zeros.
[[nodiscard]] bool constructorIgnoredDataTest()
{
    const Attributes expected{
        SMALL_SIDE, SMALL_SIDE, rapidpixel::Fourcc::GRAY, SMALL_SIZE, 0, 0};
    const std::vector<uint8_t> zeros(static_cast<size_t>(SMALL_SIZE));
    std::vector<uint8_t> data{makeData(static_cast<size_t>(SMALL_SIZE))};

    const std::array<int32_t, 5U> badSizes{
        {MIN_INT, -1, SMALL_SIZE + 1, 1000, MAX_INT}};
    for (const int32_t size : badSizes)
    {
        const rapidpixel::Frame frame{SMALL_SIDE, SMALL_SIDE,
                                      rapidpixel::Fourcc::GRAY, size,
                                      data.data()};
        if (!checkFrame(frame, expected, zeros, "Size which is not valid"))
        {
            std::cout << "Size " << size << std::endl;
            return false;
        }
    }

    const std::array<int32_t, 4U> sizes{
        {0, 1, SMALL_SIZE, MAX_INT}};
    for (const int32_t size : sizes)
    {
        const rapidpixel::Frame frame{
            SMALL_SIDE, SMALL_SIDE, rapidpixel::Fourcc::GRAY, size, nullptr};
        if (!checkFrame(frame, expected, zeros, "Data which is nullptr"))
        {
            std::cout << "Size " << size << std::endl;
            return false;
        }
    }

    return true;
}



/// Constructor with parameters which are not valid test: the frame is empty
/// and has the default pixel format.
[[nodiscard]] bool constructorNotValidTest()
{
    using rapidpixel::Fourcc;
    std::vector<uint8_t> data{makeData(size_t{4U})};

    // The sizes are the smallest ones whose data does not fit in int32_t, a
    // product which does not fit in 64 bits and negative values.
    constexpr Fourcc UNKNOWN{static_cast<Fourcc>(UNKNOWN_FOURCC)};
    const std::vector<Attributes> notValid{
        {-1, 480, Fourcc::BGR24, 0, 0, 0},
        {640, -480, Fourcc::BGR24, 0, 0, 0},
        {-640, -480, Fourcc::BGR24, 0, 0, 0},
        {MIN_INT, MIN_INT, Fourcc::GRAY, 0, 0, 0},
        {MIN_INT, 1, Fourcc::GRAY, 0, 0, 0},
        {46341, 46341, Fourcc::GRAY, 0, 0, 0},
        {26755, 26755, Fourcc::RGB24, 0, 0, 0},
        {26755, 26755, Fourcc::BGR24, 0, 0, 0},
        {26755, 26755, Fourcc::YUV24, 0, 0, 0},
        {37838, 37838, Fourcc::NV12, 0, 0, 0},
        {32768, 32768, Fourcc::YUYV, 0, 0, 0},
        {23171, 23171, Fourcc::JPEG, 0, 0, 0},
        {MAX_INT, 2, Fourcc::GRAY, 0, 0, 0},
        {1, 1, UNKNOWN, 0, 0, 0},
        {640, 480, UNKNOWN, 0, 0, 0},
        {0, 0, UNKNOWN, 0, 0, 0},
        {0, 480, UNKNOWN, 0, 0, 0}};
    for (const Attributes& params : notValid)
    {
        const rapidpixel::Frame frame{
            params.width, params.height, params.fourcc, 4, data.data()};
        if (!checkEmpty(frame, Fourcc::YUV24, "Not valid parameters"))
        {
            printAttributes("  parameters: ", params);
            return false;
        }
    }

    // The largest width and height with every pixel format.
    bool passed{true};
    for (const Fourcc fourcc : FORMATS)
    {
        const rapidpixel::Frame frame{MAX_INT, MAX_INT, fourcc};
        passed = checkEmpty(frame, Fourcc::YUV24, "Too large frame") && passed;
    }
    return passed;
}



/// Constructor of a frame without pixels test: the frame has no memory and
/// keeps the pixel format.
[[nodiscard]] bool constructorNoPixelsTest()
{
    std::vector<uint8_t> data{makeData(size_t{4U})};
    const std::vector<FrameSize> sizes{
        {0, 0}, {0, 480}, {640, 0}, {-1, 0}, {0, -1}, {0, MAX_INT}};
    for (const rapidpixel::Fourcc fourcc : FORMATS)
    {
        for (const FrameSize& size : sizes)
        {
            const rapidpixel::Frame frame{size.width, size.height, fourcc};
            const rapidpixel::Frame frameWithData{
                size.width, size.height, fourcc, 4, data.data()};
            const bool isEmpty{checkEmpty(frame, fourcc, "No pixels")};
            const bool isIgnored{checkEmpty(frameWithData, fourcc,
                                            "No pixels, data")};
            if ((!isEmpty) || (!isIgnored))
            {
                return false;
            }
        }
    }
    return true;
}



/// Copy test: the copy constructor and the assignment copy all fields and
/// the data. The copy has its own memory.
[[nodiscard]] bool copyTest()
{
    for (const rapidpixel::Fourcc fourcc : FORMATS)
    {
        for (const FrameSize& size : makeSizes())
        {
            rapidpixel::Frame source{size.width, size.height, fourcc};
            fillData(source);
            source.frameId = FRAME_ID;
            source.sourceId = SOURCE_ID;
            const Attributes attributes{readAttributes(source)};
            const std::vector<uint8_t> data{
                readData(source, static_cast<size_t>(source.size))};

            const rapidpixel::Frame copy{source};
            rapidpixel::Frame assigned{4, 4, rapidpixel::Fourcc::RGB24};
            assigned = source;
            const bool isCopied{
                checkFrame(copy, attributes, data, "Copy constructor")};
            const bool isAssigned{
                checkFrame(assigned, attributes, data, "Assignment")};
            const bool isKept{
                checkFrame(source, attributes, data, "Source of a copy")};
            if ((!isCopied) || (!isAssigned) || (!isKept))
            {
                return false;
            }
            if ((copy.data == source.data) || (assigned.data == source.data))
            {
                return fail("The copy uses the memory of the source");
            }
        }
    }
    return true;
}



/// Copy into existing memory test: a frame with the same width, height and
/// pixel format gets the data into the memory which it has. The bytes behind
/// the data stay.
[[nodiscard]] bool copyToExistingMemoryTest()
{
    using rapidpixel::Fourcc;
    rapidpixel::Frame target{SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY};
    std::vector<uint8_t> memory{makeData(static_cast<size_t>(SMALL_SIZE))};
    fillData(target);
    const uint8_t* const pointer{target.data};
    for (int32_t size{SMALL_SIZE}; size >= 0; --size)
    {
        const size_t dataSize{static_cast<size_t>(size)};
        std::vector<uint8_t> data{
            makeData(static_cast<size_t>(SMALL_SIZE), dataSize + 1U)};
        rapidpixel::Frame source{
            SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY, size, data.data()};
        source.frameId = size;
        target = source;
        static_cast<void>(std::copy_n(data.begin(), dataSize, memory.begin()));
        const Attributes expected{
            SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY, size, size, 0};
        if (!checkFrame(target, expected, memory, "Existing memory"))
        {
            return false;
        }
        if (target.data != pointer)
        {
            return fail("The existing memory is not used");
        }
    }

    // The data size of the target says how many bytes of its memory can be
    // used: it is 0 now, and larger data needs new memory.
    std::vector<uint8_t> data{makeData(size_t{1U})};
    const rapidpixel::Frame source{
        SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY, 1, data.data()};
    target = source;
    const Attributes expected{SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY, 1, 0, 0};
    if (!checkFrame(target, expected,
                    makeMemory(data, static_cast<size_t>(SMALL_SIZE)),
                    "New memory"))
    {
        return false;
    }
    if (target.data == pointer)
    {
        return fail("Memory which is too small is used");
    }

    return true;
}



/// Copy into new memory test: a frame whose width, height or pixel format is
/// different gets new memory also if its old memory is large enough.
[[nodiscard]] bool copyToNewMemoryTest()
{
    using rapidpixel::Fourcc;
    constexpr int32_t DATA_SIZE{32};
    std::vector<uint8_t> data{makeData(static_cast<size_t>(DATA_SIZE))};
    const std::vector<Attributes> sources{
        {4, 8, Fourcc::GRAY, DATA_SIZE, 1, 2},
        {8, 4, Fourcc::GRAY, DATA_SIZE, 1, 2},
        {8, 8, Fourcc::NV12, DATA_SIZE, 1, 2},
        {8, 8, Fourcc::JPEG, DATA_SIZE, 1, 2}};
    for (const Attributes& attributes : sources)
    {
        rapidpixel::Frame source{};
        setView(source, attributes, data.data());
        rapidpixel::Frame target{SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY};
        const uint8_t* const pointer{target.data};
        target = source;

        // The memory has the size of the pixel format.
        const FrameSize frameSize{attributes.width, attributes.height};
        const size_t memorySize{static_cast<size_t>(
                expectedSize(attributes.fourcc, frameSize))};
        if (!checkFrame(target, attributes, makeMemory(data, memorySize),
                        "New memory"))
        {
            return false;
        }
        if (target.data == pointer)
        {
            return fail("The memory of another frame format is used");
        }
    }
    return true;
}



/// Copy of user data test: data which the frame does not own is copied. The
/// memory of the copy is not smaller than the data, also if the pixel format
/// is not known or needs less.
[[nodiscard]] bool copyUserDataTest()
{
    using rapidpixel::Fourcc;
    constexpr Fourcc UNKNOWN{static_cast<Fourcc>(UNKNOWN_FOURCC)};
    constexpr int32_t DATA_SIZE{1000};
    std::vector<uint8_t> data{makeData(static_cast<size_t>(DATA_SIZE))};
    const std::vector<Attributes> sources{
        {0, 0, Fourcc::H264, DATA_SIZE, 5, 6},
        {8, 8, Fourcc::HEVC, DATA_SIZE, 5, 6},
        {2, 2, Fourcc::GRAY, DATA_SIZE, 5, 6},
        {10, 10, UNKNOWN, 100, 5, 6},
        {-5, 7, Fourcc::GRAY, 100, 5, 6},
        {5, -7, Fourcc::JPEG, 100, 5, 6},
        {65535, 65535, Fourcc::BGR24, 100, 5, 6}};
    for (const Attributes& attributes : sources)
    {
        rapidpixel::Frame source{};
        setView(source, attributes, data.data());
        const std::vector<uint8_t> expected{
            readData(source, static_cast<size_t>(source.size))};

        const rapidpixel::Frame copy{source};
        rapidpixel::Frame assigned{};
        assigned = source;
        const bool isCopied{
            checkFrame(copy, attributes, expected, "Copy of user data")};
        const bool isAssigned{checkFrame(assigned, attributes, expected,
                                         "Assignment of user data")};
        if ((!isCopied) || (!isAssigned))
        {
            return false;
        }
        if ((copy.data == data.data()) || (assigned.data == data.data()))
        {
            return fail("The copy uses the data of the user");
        }
    }

    return true;
}



/// Copy without data test: a source which has a data size and no data, and a
/// source with a negative data size.
[[nodiscard]] bool copyWithoutDataTest()
{
    using rapidpixel::Fourcc;
    const std::vector<uint8_t> zeros(static_cast<size_t>(SMALL_SIZE));
    std::vector<uint8_t> data{makeData(static_cast<size_t>(SMALL_SIZE))};
    const Attributes noDataAttributes{
        SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY, SMALL_SIZE, 1, 2};
    const Attributes negativeAttributes{
        SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY, -5, 1, 2};
    const Attributes emptyAttributes{
        SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY, 0, 1, 2};

    // New memory is filled with zeros. A negative data size is 0 in the copy.
    rapidpixel::Frame noData{};
    setView(noData, noDataAttributes, nullptr);
    rapidpixel::Frame negative{};
    setView(negative, negativeAttributes, data.data());
    rapidpixel::Frame first{};
    first = noData;
    rapidpixel::Frame second{};
    second = negative;
    const bool isNoDataCopied{
        checkFrame(first, noDataAttributes, zeros, "Source without data")};
    const bool isNegativeCopied{checkFrame(second, emptyAttributes, zeros,
                                           "Source with a negative size")};
    if ((!isNoDataCopied) || (!isNegativeCopied))
    {
        return false;
    }

    // A frame without a size of its own gets memory of the data size.
    rapidpixel::Frame noPixels{};
    const Attributes noPixelsAttributes{0, 0, Fourcc::H264, SMALL_SIZE, 1, 2};
    setView(noPixels, noPixelsAttributes, nullptr);
    rapidpixel::Frame third{};
    third = noPixels;
    if (!checkFrame(third, noPixelsAttributes, zeros,
                    "Source without pixels and data"))
    {
        return false;
    }

    // Existing memory: its bytes stay.
    rapidpixel::Frame target{SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY};
    fillData(target);
    const uint8_t* const pointer{target.data};
    target = noData;
    const bool isNoDataUsed{checkFrame(target, noDataAttributes, data,
                                       "Existing memory, no data")};
    target = negative;
    const bool isNegativeUsed{checkFrame(target, emptyAttributes, data,
                                         "Existing memory, negative size")};
    if ((!isNoDataUsed) || (!isNegativeUsed))
    {
        return false;
    }
    if (target.data != pointer)
    {
        return fail("The existing memory is not used");
    }

    return true;
}



/// Copy of an empty frame test: the target releases its memory and is empty.
[[nodiscard]] bool copyEmptyFrameTest()
{
    rapidpixel::Frame empty{};
    rapidpixel::Frame target{
        LARGE_WIDTH, LARGE_HEIGHT, rapidpixel::Fourcc::BGR24};
    target.frameId = FRAME_ID;
    target.sourceId = SOURCE_ID;
    target = empty;
    const rapidpixel::Frame copy{empty};
    const bool isAssigned{checkEmpty(target, rapidpixel::Fourcc::YUV24,
                                     "Assignment of an empty frame")};
    const bool isCopied{checkEmpty(copy, rapidpixel::Fourcc::YUV24,
                                   "Copy of an empty frame")};
    if ((!isAssigned) || (!isCopied))
    {
        return false;
    }

    // The empty frame gets memory again.
    rapidpixel::Frame source{ODD_WIDTH, ODD_HEIGHT, rapidpixel::Fourcc::NV12};
    fillData(source);
    target = source;
    return checkFrame(target, readAttributes(source),
                      readData(source, static_cast<size_t>(source.size)),
                      "Assignment to an empty frame");
}



/// Copy into a clone test: a clone with the same width, height and pixel
/// format writes into the memory of the original frame. With other
/// attributes the clone gets its own memory.
[[nodiscard]] bool copyToCloneTest()
{
    using rapidpixel::Fourcc;
    rapidpixel::Frame original{SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY};
    fillData(original);
    original.frameId = 1;
    const Attributes attributes{readAttributes(original)};
    rapidpixel::Frame clone{};
    original.cloneTo(clone);

    // The same attributes: the data of the original frame changes.
    rapidpixel::Frame same{SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY};
    fillData(same, OTHER_DATA);
    same.frameId = 2;
    const std::vector<uint8_t> data{
        readData(same, static_cast<size_t>(same.size))};
    clone = same;
    const bool isWritten{checkFrame(original, attributes, data,
                                    "Original frame of the clone")};
    const bool isCloneSet{checkFrame(clone, readAttributes(same), data,
                                     "Clone")};
    if ((!isWritten) || (!isCloneSet))
    {
        return false;
    }
    if (clone.data != original.data)
    {
        return fail("The clone does not use the original memory");
    }

    // Other attributes: the original frame does not change.
    rapidpixel::Frame other{4, 4, Fourcc::GRAY};
    fillData(other, 2U * OTHER_DATA);
    clone = other;
    const bool isKept{checkFrame(original, attributes, data,
                                 "Original frame after another format")};
    const bool isCloneCopied{checkFrame(
            clone,
            readAttributes(other),
            readData(other, static_cast<size_t>(other.size)),
            "Clone with own memory")};
    if ((!isKept) || (!isCloneCopied))
    {
        return false;
    }
    if (clone.data == original.data)
    {
        return fail("The clone still uses the original memory");
    }

    return true;
}



/// Copy to itself test: a frame is assigned to itself, to its clone and from
/// its clone. The data and the pointer stay, and the memory is released once.
[[nodiscard]] bool copyToItselfTest()
{
    using rapidpixel::Fourcc;
    rapidpixel::Frame frame{SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY};
    fillData(frame);
    const Attributes attributes{readAttributes(frame)};
    const std::vector<uint8_t> data{
        readData(frame, static_cast<size_t>(frame.size))};
    const uint8_t* const pointer{frame.data};

    // The reference hides the assignment to itself from the compiler.
    const rapidpixel::Frame& reference{frame};
    frame = reference;
    rapidpixel::Frame clone{};
    frame.cloneTo(clone);
    frame = clone;
    clone = frame;
    const bool isFrameKept{checkFrame(frame, attributes, data, "Frame")};
    const bool isCloneKept{checkFrame(clone, attributes, data, "Clone")};
    if ((!isFrameKept) || (!isCloneKept))
    {
        return false;
    }
    if ((frame.data != pointer) || (clone.data != pointer))
    {
        return fail("The memory of the frame changed");
    }

    // A frame without data does not get memory.
    const Attributes noDataAttributes{4, 4, Fourcc::GRAY, 16, 5, 6};
    rapidpixel::Frame noData{};
    setView(noData, noDataAttributes, nullptr);
    const rapidpixel::Frame& noDataReference{noData};
    noData = noDataReference;
    if (noData.data != nullptr)
    {
        return fail("The frame without data got memory");
    }
    if (!checkAttributes(noData, noDataAttributes, "Frame without data"))
    {
        return fail("The frame without data changed");
    }

    // Frames of different formats are assigned to each other many times.
    constexpr int32_t ROUNDS_NUMBER{10};
    rapidpixel::Frame first{SMALL_SIDE, SMALL_SIDE, Fourcc::YUV24};
    rapidpixel::Frame second{ODD_WIDTH, ODD_HEIGHT, Fourcc::GRAY};
    fillData(second);
    const Attributes expected{readAttributes(second)};
    const std::vector<uint8_t> secondData{
        readData(second, static_cast<size_t>(second.size))};
    for (int32_t i{0}; i < ROUNDS_NUMBER; ++i)
    {
        first = second;
        second = first;
        const rapidpixel::Frame copy{first};
        first = copy;
    }
    const bool isFirstSet{checkFrame(first, expected, secondData, "First")};
    const bool isSecondSet{checkFrame(second, expected, secondData, "Second")};
    return isFirstSet && isSecondSet;
}



/// Copy inside of one memory test: the source and the target of a copy are
/// parts of one buffer which overlap. The target gets the bytes which the
/// source had before the copy.
[[nodiscard]] bool copyOverlappingDataTest()
{
    constexpr size_t BUFFER_SIZE{256U};
    constexpr int32_t DATA_SIZE{100};
    const Attributes attributes{
        16, 16, rapidpixel::Fourcc::GRAY, DATA_SIZE, 1, 2};
    // The parts overlap in all bytes but one, in one byte and in no byte.
    const std::array<size_t, 5U> shifts{
        {1U, 10U, 60U, 99U, 100U}};
    for (const size_t shift : shifts)
    {
        const std::vector<uint8_t> initial{makeData(BUFFER_SIZE)};

        // The data moves to lower positions.
        std::vector<uint8_t> buffer{initial};
        rapidpixel::Frame low{};
        setView(low, attributes, buffer.data());
        rapidpixel::Frame high{};
        setView(high, attributes, &buffer[shift]);
        low = high;
        std::vector<uint8_t> expected{initial};
        static_cast<void>(std::copy_n(makeData(BUFFER_SIZE, shift).begin(),
                                      DATA_SIZE, expected.begin()));
        if (buffer != expected)
        {
            std::cout << "Wrong move of the data down by " << shift
                      << std::endl;
            return false;
        }

        // The data moves to higher positions.
        buffer = initial;
        high = low;
        expected = initial;
        for (size_t i{0U}; i < static_cast<size_t>(DATA_SIZE); ++i)
        {
            expected[shift + i] = initial[i];
        }
        if (buffer != expected)
        {
            std::cout << "Wrong move of the data up by " << shift
                      << std::endl;
            return false;
        }
    }

    return true;
}



/// Copy of a part of the own memory test: the target gets new memory, and
/// the old memory which holds the source is released after the copy.
[[nodiscard]] bool copyOwnPartTest()
{
    constexpr size_t START{5U};
    constexpr int32_t SIDE{32};
    rapidpixel::Frame frame{SIDE, SIDE, rapidpixel::Fourcc::GRAY};
    fillData(frame);
    rapidpixel::Frame part{};
    const Attributes attributes{
        SMALL_SIDE, SMALL_SIDE, rapidpixel::Fourcc::GRAY, SMALL_SIZE, 1, 2};
    setView(part, attributes, &frame.data[START]);
    frame = part;
    const std::vector<uint8_t> expected{
        makeData(static_cast<size_t>(SMALL_SIZE), START)};
    return checkFrame(frame, attributes, expected, "Part of the own memory");
}



/// Clone test: the clone has the fields of the frame and uses its memory.
[[nodiscard]] bool cloneTest()
{
    for (const rapidpixel::Fourcc fourcc : FORMATS)
    {
        for (const FrameSize& size : makeSizes())
        {
            rapidpixel::Frame source{size.width, size.height, fourcc};
            fillData(source);
            source.frameId = FRAME_ID;
            source.sourceId = SOURCE_ID;
            const Attributes attributes{readAttributes(source)};
            const std::vector<uint8_t> data{
                readData(source, static_cast<size_t>(source.size))};

            // One clone was empty, the other one had its own memory.
            rapidpixel::Frame first{};
            source.cloneTo(first);
            rapidpixel::Frame second{4, 4, rapidpixel::Fourcc::RGB24};
            source.cloneTo(second);
            const bool isFirstSet{checkFrame(first, attributes, data,
                                             "First clone")};
            const bool isSecondSet{checkFrame(second, attributes, data,
                                              "Second clone")};
            const bool isKept{checkFrame(source, attributes, data,
                                         "Source of a clone")};
            if ((!isFirstSet) || (!isSecondSet) || (!isKept))
            {
                return false;
            }
            if ((first.data != source.data) || (second.data != source.data))
            {
                return fail("The clone does not use the memory of the source");
            }
        }
    }
    return true;
}



/// Clone of a clone test: frames which use one memory are cloned to each
/// other. The memory belongs to the frame which allocated it and is released
/// once: the sanitizers check it.
[[nodiscard]] bool cloneOfCloneTest()
{
    rapidpixel::Frame source{SMALL_SIDE, SMALL_SIDE, rapidpixel::Fourcc::GRAY};
    fillData(source);
    const Attributes attributes{readAttributes(source)};
    const std::vector<uint8_t> data{
        readData(source, static_cast<size_t>(source.size))};
    const uint8_t* const pointer{source.data};

    // The frame is cloned to itself, twice to one clone and back from the
    // clone.
    source.cloneTo(source);
    rapidpixel::Frame clone{};
    source.cloneTo(clone);
    source.cloneTo(clone);
    clone.cloneTo(source);
    const bool isSourceKept{checkFrame(source, attributes, data, "Source")};
    const bool isCloneKept{checkFrame(clone, attributes, data, "Clone")};
    if ((!isSourceKept) || (!isCloneKept))
    {
        return false;
    }
    if ((source.data != pointer) || (clone.data != pointer))
    {
        return fail("The memory of the frame changed");
    }

    // The clone of a clone stays valid when the first clone is released.
    rapidpixel::Frame second{};
    clone.cloneTo(second);
    clone.release();
    const bool isReleased{checkEmpty(clone, rapidpixel::Fourcc::GRAY,
                                     "Released clone")};
    const bool isSecondKept{checkFrame(second, attributes, data,
                                       "Clone of a clone")};
    const bool isStillKept{checkFrame(source, attributes, data,
                                      "Source after release of a clone")};
    return isReleased && isSecondKept && isStillKept;
}



/// Clone of an empty frame test: the clone releases its memory and is empty.
[[nodiscard]] bool cloneEmptyFrameTest()
{
    rapidpixel::Frame empty{};
    empty.fourcc = rapidpixel::Fourcc::JPEG;
    rapidpixel::Frame target{SMALL_SIDE, SMALL_SIDE, rapidpixel::Fourcc::GRAY};
    empty.cloneTo(target);
    const bool isEmpty{checkEmpty(target, rapidpixel::Fourcc::JPEG,
                                  "Clone of an empty frame")};

    // All fields are copied as they are, also values which are not valid.
    rapidpixel::Frame notValid{};
    const Attributes attributes{
        -1, -2, static_cast<rapidpixel::Fourcc>(UNKNOWN_FOURCC), -3, -4, -5};
    setView(notValid, attributes, nullptr);
    notValid.cloneTo(target);
    const bool isCopied{checkAttributes(target, attributes,
                                        "Clone of fields which are not valid")};
    if (target.data != nullptr)
    {
        return fail("The clone of a frame without data has data");
    }
    return isEmpty && isCopied;
}



/// Compare two frames with both operators in both directions. The operators
/// must give the same answer: the frames are equal or not. They also take
/// constant frames.
[[nodiscard]] bool checkCompare(
        const rapidpixel::Frame& first, const rapidpixel::Frame& second,
        bool isEqual, const char* text)
{
    const bool isFirstEqual{first == second};
    const bool isSecondEqual{second == first};
    const bool isFirstDifferent{first != second};
    const bool isSecondDifferent{second != first};
    const bool isRight{
        (isFirstEqual == isEqual) && (isSecondEqual == isEqual) &&
        (isFirstDifferent != isEqual) && (isSecondDifferent != isEqual)};
    if (!isRight)
    {
        std::cout << text << ": the frames must be "
                  << (isEqual ? "equal" : "different") << std::endl;
    }
    return isRight;
}



/// Compare test: two frames are equal if all fields and all bytes of the
/// data are equal.
[[nodiscard]] bool compareTest()
{
    using rapidpixel::Fourcc;
    std::vector<uint8_t> data{makeData(TINY_SIZE)};
    std::vector<uint8_t> sameData{data};
    const Attributes attributes{4, 4, Fourcc::GRAY, 16, 5, 6};
    rapidpixel::Frame first{};
    setView(first, attributes, data.data());
    rapidpixel::Frame second{};
    setView(second, attributes, sameData.data());
    rapidpixel::Frame clone{};
    first.cloneTo(clone);
    const bool isCopyEqual{checkCompare(first, second, true, "Equal frames")};
    const bool isCloneEqual{checkCompare(first, clone, true, "Clone")};
    const bool isSelfEqual{checkCompare(first, first, true, "One frame")};
    if ((!isCopyEqual) || (!isCloneEqual) || (!isSelfEqual))
    {
        return false;
    }

    // One field is different.
    const std::vector<Attributes> others{
        {5, 4, Fourcc::GRAY, 16, 5, 6},
        {4, 5, Fourcc::GRAY, 16, 5, 6},
        {4, 4, Fourcc::NV12, 16, 5, 6},
        {4, 4, Fourcc::GRAY, 15, 5, 6},
        {4, 4, Fourcc::GRAY, 16, 4, 6},
        {4, 4, Fourcc::GRAY, 16, 5, 7}};
    for (const Attributes& other : others)
    {
        setView(second, other, sameData.data());
        if (!checkCompare(first, second, false, "Another field"))
        {
            printAttributes("  second frame: ", other);
            return false;
        }
    }

    // One byte of the data is different.
    setView(second, attributes, sameData.data());
    const size_t dataSize{sameData.size()};
    for (size_t i{0U}; i < dataSize; ++i)
    {
        const uint8_t value{sameData[i]};
        sameData[i] = static_cast<uint8_t>(
                static_cast<uint32_t>(value) ^ BYTE_MASK);
        if (!checkCompare(first, second, false, "Another byte"))
        {
            std::cout << "Byte " << i << std::endl;
            return false;
        }
        sameData[i] = value;
    }
    if (!checkCompare(first, second, true, "Equal frames again"))
    {
        return false;
    }

    // The smallest frames: one byte of data.
    const Attributes oneByte{1, 1, Fourcc::GRAY, 1, 5, 6};
    setView(first, oneByte, data.data());
    setView(second, oneByte, &data[size_t{1U}]);
    return checkCompare(first, second, false, "Frames with one byte");
}



/// Compare of large frames test: a difference is found at any distance from
/// the start of the data.
[[nodiscard]] bool compareLargeFramesTest()
{
    constexpr size_t STEP{997U};
    constexpr int32_t WIDTH{200};
    constexpr int32_t HEIGHT{100};
    rapidpixel::Frame first{WIDTH, HEIGHT, rapidpixel::Fourcc::BGR24};
    fillData(first);
    const rapidpixel::Frame second{first};
    if (!checkCompare(first, second, true, "Equal large frames"))
    {
        return false;
    }
    const size_t size{static_cast<size_t>(second.size)};
    for (size_t pos{size - 1U}; pos >= STEP; pos -= STEP)
    {
        const uint8_t value{second.data[pos]};
        second.data[pos] = static_cast<uint8_t>(
                static_cast<uint32_t>(value) ^ 1U);
        if (!checkCompare(first, second, false, "Another byte"))
        {
            std::cout << "Byte " << pos << std::endl;
            return false;
        }
        second.data[pos] = value;
    }
    return checkCompare(first, second, true, "Equal large frames again");
}



/// Compare without data test: frames without data, with a data size of 0 and
/// with a negative data size.
[[nodiscard]] bool compareWithoutDataTest()
{
    using rapidpixel::Fourcc;
    std::vector<uint8_t> data{makeData(TINY_SIZE)};
    std::vector<uint8_t> otherData{makeData(TINY_SIZE, size_t{1U})};
    const Attributes attributes{4, 4, Fourcc::GRAY, 16, 5, 6};
    rapidpixel::Frame withData{};
    setView(withData, attributes, data.data());
    rapidpixel::Frame noData{};
    setView(noData, attributes, nullptr);
    rapidpixel::Frame sameNoData{};
    setView(sameNoData, attributes, nullptr);
    const bool isDifferent{checkCompare(withData, noData, false,
                                        "Frame without data")};
    const bool isEqual{checkCompare(noData, sameNoData, true,
                                    "Two frames without data")};
    if ((!isDifferent) || (!isEqual))
    {
        return false;
    }

    // The data is not compared if the data size is not positive.
    rapidpixel::Frame first{};
    rapidpixel::Frame second{};
    const std::array<int32_t, 3U> sizes{
        {0, -1, MIN_INT}};
    for (const int32_t size : sizes)
    {
        const Attributes noSize{4, 4, Fourcc::GRAY, size, 5, 6};
        setView(first, noSize, data.data());
        setView(second, noSize, otherData.data());
        const bool isSizeEqual{checkCompare(first, second, true,
                                            "Size which is not positive")};
        second.data = nullptr;
        const bool isNoDataEqual{checkCompare(
                first,
                second,
                true,
                "Size which is not positive, no data")};
        if ((!isSizeEqual) || (!isNoDataEqual))
        {
            std::cout << "Size " << size << std::endl;
            return false;
        }
    }

    return true;
}



/// Release test: the frame is empty, only the pixel format stays. The data
/// of other frames and of the user is not released.
[[nodiscard]] bool releaseTest()
{
    // The second call changes nothing.
    rapidpixel::Frame frame{
        LARGE_WIDTH, LARGE_HEIGHT, rapidpixel::Fourcc::RGB24};
    frame.frameId = FRAME_ID;
    frame.sourceId = SOURCE_ID;
    frame.release();
    const bool isReleased{checkEmpty(frame, rapidpixel::Fourcc::RGB24,
                                     "Released frame")};
    frame.release();
    const bool isStillEmpty{checkEmpty(frame, rapidpixel::Fourcc::RGB24,
                                       "Second release")};

    // The frame can be used again.
    rapidpixel::Frame source{ODD_WIDTH, ODD_HEIGHT, rapidpixel::Fourcc::YUYV};
    fillData(source);
    frame = source;
    const bool isUsed{checkFrame(
            frame,
            readAttributes(source),
            readData(source, static_cast<size_t>(source.size)),
            "Frame after release")};
    if ((!isReleased) || (!isStillEmpty) || (!isUsed))
    {
        return false;
    }

    // Data of the user.
    std::vector<uint8_t> data{makeData(TINY_SIZE)};
    const Attributes attributes{4, 4, rapidpixel::Fourcc::GRAY, 16, 5, 6};
    rapidpixel::Frame view{};
    setView(view, attributes, data.data());
    view.release();
    if (data != makeData(TINY_SIZE))
    {
        return fail("The data of the user changed");
    }
    return checkEmpty(view, rapidpixel::Fourcc::GRAY, "Released user data");
}



/// Serialized format test: the bytes of a known frame are compared with the
/// bytes which the documentation gives. They are the same on every computer.
[[nodiscard]] bool serializedFormatTest()
{
    const std::vector<uint8_t> known{makeKnownData()};
    const Attributes attributes{2, 2, rapidpixel::Fourcc::GRAY, 4, 3, -4};
    const std::vector<uint8_t> expected{10U, 11U, 12U, 13U};
    std::vector<uint8_t> data{expected};
    rapidpixel::Frame frame{};
    setView(frame, attributes, data.data());
    if (serializeFrame(frame) != known)
    {
        return fail("Wrong bytes of the serialized frame");
    }

    rapidpixel::Frame decoded{};
    if (!deserializeFrame(decoded, known))
    {
        return fail("Can't deserialize the known data");
    }
    return checkFrame(decoded, attributes, expected, "Known data");
}



/// Serialization test: frames of all pixel formats are serialized and
/// deserialized, into an empty frame and into a frame with memory.
[[nodiscard]] bool serializationTest()
{
    for (const rapidpixel::Fourcc fourcc : FORMATS)
    {
        for (const FrameSize& size : makeSizes())
        {
            rapidpixel::Frame source{size.width, size.height, fourcc};
            fillData(source);
            source.frameId = MAX_INT;
            source.sourceId = MIN_INT;
            const Attributes attributes{readAttributes(source)};
            const std::vector<uint8_t> data{
                readData(source, static_cast<size_t>(source.size))};
            const std::vector<uint8_t> serialized{serializeFrame(source)};

            rapidpixel::Frame first{};
            const bool isFirstRead{deserializeFrame(first, serialized)};
            rapidpixel::Frame second{
                ODD_WIDTH, ODD_HEIGHT, rapidpixel::Fourcc::NV12};
            const bool isSecondRead{deserializeFrame(second, serialized)};
            if ((!isFirstRead) || (!isSecondRead))
            {
                printAttributes("Can't deserialize ", attributes);
                return false;
            }
            const bool isKept{checkFrame(source, attributes, data,
                                         "Serialized frame")};
            const bool isFirstSet{checkFrame(first, attributes, data,
                                             "Deserialized empty frame")};
            const bool isSecondSet{checkFrame(second, attributes, data,
                                              "Deserialized frame")};
            if ((!isKept) || (!isFirstSet) || (!isSecondSet))
            {
                return false;
            }
        }
    }
    return true;
}



/// Serialization without data test: only the header is written if the frame
/// has no data. Nothing is written without a buffer.
[[nodiscard]] bool serializationWithoutDataTest()
{
    using rapidpixel::Fourcc;
    std::vector<uint8_t> data{makeData(TINY_SIZE)};
    const std::vector<Attributes> sources{
        {4, 4, Fourcc::GRAY, 0, 5, 6},
        {4, 4, Fourcc::GRAY, -1, 5, 6},
        {4, 4, Fourcc::GRAY, MIN_INT, 5, 6},
        {-1, -2, static_cast<Fourcc>(UNKNOWN_FOURCC), -3, -4, -5}};
    for (const Attributes& attributes : sources)
    {
        rapidpixel::Frame frame{};
        setView(frame, attributes, data.data());
        const std::vector<uint8_t> serialized{serializeFrame(frame)};
        if (serialized.size() != static_cast<size_t>(HEADER_SIZE))
        {
            return fail("The header is not serialized");
        }
        // The data size is 0, all other fields are written as they are.
        const bool isRight{
            (loadNumber(serialized, WIDTH_POS) == attributes.width) &&
            (loadNumber(serialized, HEIGHT_POS) == attributes.height) &&
            (loadNumber(serialized, FOURCC_POS) ==
             static_cast<int32_t>(attributes.fourcc)) &&
            (loadNumber(serialized, SIZE_POS) == 0) &&
            (loadNumber(serialized, FRAME_ID_POS) == attributes.frameId) &&
            (loadNumber(serialized, SOURCE_ID_POS) == attributes.sourceId)};
        if (!isRight)
        {
            printAttributes("Wrong header of ", attributes);
            return false;
        }
    }

    // A data size without data.
    rapidpixel::Frame noData{};
    const Attributes noDataAttributes{4, 4, Fourcc::GRAY, 16, 5, 6};
    setView(noData, noDataAttributes, nullptr);
    std::vector<uint8_t> buffer(static_cast<size_t>(HEADER_SIZE), FILL_BYTE);
    int32_t size{SIZE_BEFORE_CALL};
    noData.serialize(buffer.data(), size);
    if ((size != HEADER_SIZE) || (loadNumber(buffer, SIZE_POS) != 0))
    {
        return fail("A frame without data is not serialized as a header");
    }

    // No buffer.
    size = SIZE_BEFORE_CALL;
    noData.serialize(nullptr, size);
    if (size != 0)
    {
        return fail("The size without a buffer is not 0");
    }

    return true;
}



/// Serialization of a too large frame test: nothing is written if the size
/// of the serialized data does not fit in int32_t.
[[nodiscard]] bool serializationTooLargeTest()
{
    std::vector<uint8_t> data{makeData(TINY_SIZE)};
    std::vector<uint8_t> buffer(static_cast<size_t>(HEADER_SIZE), FILL_BYTE);
    const std::vector<uint8_t> expected{buffer};
    const std::array<int32_t, 3U> sizes{
        {(MAX_INT - HEADER_SIZE) + 1, MAX_INT - 1, MAX_INT}};
    for (const int32_t dataSize : sizes)
    {
        const Attributes attributes{
            4, 4, rapidpixel::Fourcc::GRAY, dataSize, 5, 6};
        rapidpixel::Frame frame{};
        setView(frame, attributes, data.data());
        int32_t size{SIZE_BEFORE_CALL};
        frame.serialize(buffer.data(), size);
        if ((size != 0) || (buffer != expected))
        {
            std::cout << "Data size " << dataSize << " is not rejected"
                      << std::endl;
            return false;
        }
    }
    return true;
}



/// Check that data is rejected and that the frame stays as it is.
[[nodiscard]] bool isRejected(const std::vector<uint8_t>& data)
{
    rapidpixel::Frame frame{4, 4, rapidpixel::Fourcc::NV12};
    fillData(frame);
    frame.frameId = 1;
    frame.sourceId = 2;
    const Attributes attributes{readAttributes(frame)};
    const std::vector<uint8_t> memory{
        readData(frame, static_cast<size_t>(frame.size))};
    const uint8_t* const pointer{frame.data};
    if (deserializeFrame(frame, data))
    {
        return fail("Data which is not valid is accepted");
    }
    if (frame.data != pointer)
    {
        return fail("Rejected data changed the memory of the frame");
    }
    return checkFrame(frame, attributes, memory, "Rejected data");
}



/// Check that data with a changed byte is rejected. Data which is equal to the
/// known data is not checked.
[[nodiscard]] bool isChangeRejected(
        const std::vector<uint8_t>& data, const std::vector<uint8_t>& known)
{
    if (data == known)
    {
        return true;
    }
    return isRejected(data);
}



/// Deserialization of not valid data test: every truncation of the data,
/// longer data, wrong versions and a pointer which is nullptr are rejected.
[[nodiscard]] bool deserializationNotValidDataTest()
{
    const std::vector<uint8_t> known{makeKnownData()};
    std::vector<uint8_t> data{known};
    while (!data.empty())
    {
        data.pop_back();
        if (!isRejected(data))
        {
            std::cout << "Data of " << data.size() << " bytes" << std::endl;
            return false;
        }
    }
    data = known;
    data.push_back(FILL_BYTE);
    if (!isRejected(data))
    {
        return fail("Data with one more byte");
    }

    // Every other value of the two bytes of the version.
    const std::array<size_t, 2U> positions{
        {MAJOR_POS, MINOR_POS}};
    for (const size_t pos : positions)
    {
        data = known;
        for (uint32_t value{0U}; value < BYTE_VALUES_NUMBER; ++value)
        {
            data[pos] = static_cast<uint8_t>(value);
            if (!isChangeRejected(data, known))
            {
                std::cout << "Value " << value << " of byte " << pos
                          << std::endl;
                return false;
            }
        }
    }

    // Data which is nullptr and sizes which are not positive.
    rapidpixel::Frame frame{};
    data = known;
    const int32_t dataSize{static_cast<int32_t>(data.size())};
    const bool isNullRead{frame.deserialize(nullptr, dataSize)};
    const bool isZeroRead{frame.deserialize(data.data(), 0)};
    const bool isNegativeRead{frame.deserialize(data.data(), -dataSize)};
    const bool isMinimumRead{frame.deserialize(data.data(), MIN_INT)};
    if (isNullRead || isZeroRead || isNegativeRead || isMinimumRead)
    {
        return fail("Data without an address or a size is accepted");
    }
    return checkEmpty(frame, rapidpixel::Fourcc::YUV24, "Rejected data");
}



/// Deserialization of not valid fields test: a header with a width, a
/// height, a pixel format or a data size which is not valid is rejected.
[[nodiscard]] bool deserializationNotValidFieldsTest()
{
    // One field of the known data: its position and its value.
    struct Field
    {
        // Position in the data.
        size_t pos{0U};
        // Value which is not valid.
        int32_t value{0};
    };
    const std::vector<uint8_t> known{makeKnownData()};
    const std::vector<Field> fields{
        {WIDTH_POS, -1},
        {WIDTH_POS, -2},
        {WIDTH_POS, MIN_INT},
        {WIDTH_POS, MAX_INT},
        {HEIGHT_POS, -1},
        {HEIGHT_POS, MIN_INT},
        {HEIGHT_POS, MAX_INT},
        {FOURCC_POS, 0},
        {FOURCC_POS, UNKNOWN_FOURCC},
        {SIZE_POS, 3},
        {SIZE_POS, 5},
        {SIZE_POS, 0},
        {SIZE_POS, -1},
        {SIZE_POS, MAX_INT}};
    for (const Field& field : fields)
    {
        std::vector<uint8_t> data{known};
        storeNumber(data, field.pos, field.value);
        if (!isRejected(data))
        {
            std::cout << "Value " << field.value << " at position "
                      << field.pos << std::endl;
            return false;
        }
    }

    // Frames with a negative width or height and frames whose data does not fit
    // in int32_t.
    using rapidpixel::Fourcc;
    const std::vector<Attributes> notValid{
        {0, -1, Fourcc::GRAY, 0, 0, 0},
        {-1, 0, Fourcc::GRAY, 0, 0, 0},
        {-1, -1, Fourcc::GRAY, 0, 0, 0},
        {0, -2, Fourcc::NV12, 0, 0, 0},
        {46341, 46341, Fourcc::GRAY, 0, 0, 0},
        {26755, 26755, Fourcc::BGR24, 0, 0, 0},
        {37838, 37838, Fourcc::NV12, 0, 0, 0},
        {32768, 32768, Fourcc::YUYV, 0, 0, 0},
        {23171, 23171, Fourcc::JPEG, 0, 0, 0},
        {MAX_INT, MAX_INT, Fourcc::GRAY, 0, 0, 0},
        {MAX_INT, MAX_INT, Fourcc::HEVC, 0, 0, 0}};
    for (const Attributes& attributes : notValid)
    {
        std::vector<uint8_t> data{known};
        storeNumber(data, WIDTH_POS, attributes.width);
        storeNumber(data, HEIGHT_POS, attributes.height);
        storeNumber(data, FOURCC_POS,
                    static_cast<int32_t>(attributes.fourcc));
        if (!isRejected(data))
        {
            printAttributes("  data of ", attributes);
            return false;
        }
    }

    return true;
}



/// Make the serialized data of a frame with the attributes and the data. The
/// data size is the size of the data.
[[nodiscard]] std::vector<uint8_t> makeSerialized(
        const Attributes& attributes, const std::vector<uint8_t>& data)
{
    std::vector<uint8_t> serialized{makeKnownData()};
    serialized.resize(static_cast<size_t>(HEADER_SIZE));
    storeNumber(serialized, WIDTH_POS, attributes.width);
    storeNumber(serialized, HEIGHT_POS, attributes.height);
    storeNumber(serialized, FOURCC_POS,
                static_cast<int32_t>(attributes.fourcc));
    storeNumber(serialized, SIZE_POS, attributes.size);
    storeNumber(serialized, FRAME_ID_POS, attributes.frameId);
    storeNumber(serialized, SOURCE_ID_POS, attributes.sourceId);
    static_cast<void>(serialized.insert(serialized.end(), data.begin(),
                                        data.end()));
    return serialized;
}



/// Deserialization of large frames test: a frame which needs more than 256 MB
/// of memory is accepted only if its data has at least one byte for every
/// 1024 bytes of the memory.
[[nodiscard]] bool deserializationLargeFrameTest()
{
    using rapidpixel::Fourcc;
    // The memory of the first two frames has 268435456 bytes. The memory of
    // the last two frames has 1024 bytes for every byte of the data.
    const std::vector<Attributes> accepted{
        {16384, 16384, Fourcc::GRAY, 0, 1, 2},
        {8192, 8192, Fourcc::HEVC, 1, 3, 4},
        {16384, 16385, Fourcc::GRAY, 262160, 5, 6},
        {8192, 8193, Fourcc::H264, 262176, 7, 8}};
    for (const Attributes& attributes : accepted)
    {
        const std::vector<uint8_t> data{
            makeData(static_cast<size_t>(attributes.size))};
        rapidpixel::Frame frame{};
        bool isCorrect{
            deserializeFrame(frame, makeSerialized(attributes, data))};
        if (isCorrect)
        {
            isCorrect = checkFrame(frame, attributes, data, "Large frame");
        }
        if (!isCorrect)
        {
            printAttributes("  not accepted: ", attributes);
            return false;
        }
        // The memory behind the data is filled with zeros up to its end.
        const FrameSize frameSize{frame.width, frame.height};
        const int32_t memorySize{expectedSize(frame.fourcc, frameSize)};
        const size_t lastPos{static_cast<size_t>(memorySize) - 1U};
        if (static_cast<uint32_t>(frame.data[lastPos]) != 0U)
        {
            return fail("The last byte of the memory is not 0");
        }
    }

    // The same frames with one byte less and the largest frames without data
    // or with little data.
    const std::vector<Attributes> rejected{
        {16384, 16385, Fourcc::GRAY, 262159, 0, 0},
        {8192, 8193, Fourcc::H264, 262175, 0, 0},
        {16384, 16385, Fourcc::GRAY, 0, 0, 0},
        {8192, 8193, Fourcc::HEVC, 1, 0, 0},
        {46340, 46340, Fourcc::GRAY, 0, 0, 0},
        {32767, 32767, Fourcc::YUYV, 0, 0, 0},
        {23170, 23170, Fourcc::JPEG, 262144, 0, 0},
        {1, MAX_INT, Fourcc::GRAY, 0, 0, 0}};
    bool passed{true};
    for (const Attributes& attributes : rejected)
    {
        const std::vector<uint8_t> data{
            makeData(static_cast<size_t>(attributes.size))};
        if (!isRejected(makeSerialized(attributes, data)))
        {
            printAttributes("  not rejected: ", attributes);
            passed = false;
        }
    }
    return passed;
}



/// Deserialization into existing memory test: a frame with the same width,
/// height and pixel format gets the data into the memory which it has. The
/// bytes behind the data stay.
[[nodiscard]] bool deserializationToExistingMemoryTest()
{
    using rapidpixel::Fourcc;
    rapidpixel::Frame frame{SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY};
    fillData(frame);
    std::vector<uint8_t> memory{makeData(static_cast<size_t>(SMALL_SIZE))};
    const uint8_t* const pointer{frame.data};
    for (int32_t size{SMALL_SIZE}; size >= 0; --size)
    {
        const size_t dataSize{static_cast<size_t>(size)};
        const std::vector<uint8_t> data{makeData(dataSize, dataSize + 1U)};
        const Attributes attributes{
            SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY, size, size, -size};
        if (!deserializeFrame(frame, makeSerialized(attributes, data)))
        {
            return fail("Can't deserialize into existing memory");
        }
        static_cast<void>(std::copy(data.begin(), data.end(),
                                    memory.begin()));
        if (!checkFrame(frame, attributes, memory, "Existing memory"))
        {
            return false;
        }
        if (frame.data != pointer)
        {
            return fail("The existing memory is not used");
        }
    }

    // The memory of a clone is the memory of the original frame.
    rapidpixel::Frame original{SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY};
    const Attributes kept{readAttributes(original)};
    rapidpixel::Frame clone{};
    original.cloneTo(clone);
    const std::vector<uint8_t> data{
        makeData(static_cast<size_t>(SMALL_SIZE), OTHER_DATA)};
    const Attributes attributes{
        SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY, SMALL_SIZE, 5, 6};
    if (!deserializeFrame(clone, makeSerialized(attributes, data)))
    {
        return fail("Can't deserialize into a clone");
    }
    const bool isCloneSet{checkFrame(clone, attributes, data, "Clone")};
    const bool isWritten{checkFrame(original, kept, data,
                                    "Original frame of the clone")};
    return isCloneSet && isWritten;
}



/// Deserialization into new memory test: the memory has the larger one of
/// the size of the pixel format and the data size. The bytes behind the data
/// are zeros.
[[nodiscard]] bool deserializationToNewMemoryTest()
{
    using rapidpixel::Fourcc;
    // Less data than the pixel format needs, more data, no data, no pixels.
    const std::vector<Attributes> sources{
        {4, 8, Fourcc::GRAY, 10, 5, 6},
        {8, 8, Fourcc::NV12, 10, 5, 6},
        {1, 1, Fourcc::BGR24, 4096, 5, 6},
        {4, 4, Fourcc::GRAY, 0, 5, 6},
        {0, 0, Fourcc::JPEG, 100, 5, 6},
        {0, 7, Fourcc::H264, 100, 5, 6}};
    for (const Attributes& attributes : sources)
    {
        const FrameSize frameSize{attributes.width, attributes.height};
        const std::vector<uint8_t> data{
            makeData(static_cast<size_t>(attributes.size))};
        const int32_t memorySize{std::max(
                expectedSize(attributes.fourcc, frameSize),
                attributes.size)};
        const std::vector<uint8_t> memory{
            makeMemory(data, static_cast<size_t>(memorySize))};
        const std::vector<uint8_t> serialized{
            makeSerialized(attributes, data)};

        rapidpixel::Frame empty{};
        rapidpixel::Frame frame{SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY};
        const uint8_t* const pointer{frame.data};
        const bool isEmptyRead{deserializeFrame(empty, serialized)};
        const bool isFrameRead{deserializeFrame(frame, serialized)};
        if ((!isEmptyRead) || (!isFrameRead))
        {
            printAttributes("Can't deserialize ", attributes);
            return false;
        }
        const bool isEmptySet{checkFrame(empty, attributes, memory,
                                         "Memory of an empty frame")};
        const bool isFrameSet{checkFrame(frame, attributes, memory,
                                         "Memory of a frame")};
        if ((!isEmptySet) || (!isFrameSet))
        {
            return false;
        }
        if (frame.data == pointer)
        {
            return fail("The memory of another frame format is used");
        }
    }

    // A frame without pixels and data releases its memory.
    rapidpixel::Frame frame{SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY};
    const Attributes noPixels{0, 0, Fourcc::HEVC, 0, 0, 0};
    if (!deserializeFrame(
            frame,
            makeSerialized(noPixels, std::vector<uint8_t>{})))
    {
        return fail("Can't deserialize a frame without pixels");
    }
    return checkEmpty(frame, Fourcc::HEVC, "Frame without pixels");
}



/// Deserialization from the own memory test: a frame which carries a
/// serialized frame is deserialized into itself.
[[nodiscard]] bool deserializationFromOwnMemoryTest()
{
    using rapidpixel::Fourcc;
    // Another pixel format: new memory, the old one is released after the
    // copy.
    constexpr int32_t CARRIER_SIDE{64};
    rapidpixel::Frame source{SMALL_SIDE, ODD_HEIGHT, Fourcc::GRAY};
    fillData(source);
    source.frameId = FRAME_ID;
    source.sourceId = SOURCE_ID;
    const Attributes attributes{readAttributes(source)};
    const std::vector<uint8_t> data{
        readData(source, static_cast<size_t>(source.size))};
    rapidpixel::Frame carrier{CARRIER_SIDE, CARRIER_SIDE, Fourcc::JPEG};
    int32_t size{0};
    source.serialize(carrier.data, size);
    carrier.size = size;
    if (!carrier.deserialize(carrier.data, carrier.size))
    {
        return fail("Can't deserialize from the own memory");
    }
    if (!checkFrame(carrier, attributes, data, "New memory"))
    {
        return false;
    }

    // The same width, height and pixel format: the data moves inside of the
    // memory of the frame.
    const Attributes expected{16, 16, Fourcc::GRAY, 200, 0, 0};
    rapidpixel::Frame part{expected.width, expected.height, expected.fourcc};
    fillData(part);
    part.size = expected.size;
    rapidpixel::Frame packed{part};
    const uint8_t* const pointer{packed.data};
    part.serialize(packed.data, size);
    if (!packed.deserialize(packed.data, size))
    {
        return fail("Can't deserialize inside of the own memory");
    }
    if (packed.data != pointer)
    {
        return fail("The existing memory is not used");
    }
    return checkFrame(packed, expected,
                      makeData(static_cast<size_t>(expected.size)),
                      "Existing memory");
}



/// Make damaged data from valid serialized data: random byte replacement
/// (modes 0 and 2), another length (modes 1 and 2) or random fields with
/// small values (mode 3). The data must have a header.
[[nodiscard]] std::vector<uint8_t> makeDamagedData(
        TestRandom& random, const std::vector<uint8_t>& valid)
{
    // The data of the test is small: its size fits in uint32_t.
    const uint32_t size{static_cast<uint32_t>(valid.size())};
    std::vector<uint8_t> data{valid};
    const uint32_t mode{random.nextNumber(4U)};
    if ((mode == 0U) || (mode == 2U))
    {
        const uint32_t changes{1U + random.nextNumber(3U)};
        for (uint32_t i{0U}; i < changes; ++i)
        {
            const size_t pos{static_cast<size_t>(random.nextNumber(size))};
            data[pos] =
                static_cast<uint8_t>(random.nextNumber(BYTE_VALUES_NUMBER));
        }
    }
    if ((mode == 1U) || (mode == 2U))
    {
        data.resize(static_cast<size_t>(random.nextNumber(size + 4U)));
    }
    if (mode == 3U)
    {
        const std::array<size_t, 3U> positions{
            {WIDTH_POS, HEIGHT_POS, SIZE_POS}};
        const size_t field{static_cast<size_t>(random.nextNumber(3U))};
        const int32_t number{
            static_cast<int32_t>(random.nextNumber(SMALL_NUMBERS_NUMBER)) - 4};
        storeNumber(data, positions[field], number);
    }
    return data;
}



/// Check if the header of the data describes a frame with more pixels than
/// the damaged data test uses.
[[nodiscard]] bool isTooLarge(const std::vector<uint8_t>& data) noexcept
{
    if (data.size() < static_cast<size_t>(HEADER_SIZE))
    {
        return false;
    }
    const int64_t width{static_cast<int64_t>(loadNumber(data, WIDTH_POS))};
    const int64_t height{static_cast<int64_t>(loadNumber(data, HEIGHT_POS))};
    return (width > 0) && (height > 0) &&
           ((width * height) > MAX_DAMAGED_PIXELS);
}



/// Damaged data test: rejected data does not change the frame, a frame which
/// was read gives the same data again. Both accepted and rejected samples
/// must be met.
[[nodiscard]] bool damagedDataTest()
{
    TestRandom random{};
    int32_t acceptedNumber{0};
    int32_t rejectedNumber{0};
    for (int32_t i{0}; i < DAMAGED_SAMPLES_NUMBER; ++i)
    {
        const size_t format{static_cast<size_t>(
                random.nextNumber(static_cast<uint32_t>(FORMATS_NUMBER)))};
        rapidpixel::Frame source{ODD_WIDTH, ODD_HEIGHT, FORMATS[format]};
        const size_t first{
            static_cast<size_t>(random.nextNumber(FIRST_BYTES_NUMBER))};
        fillData(source, first);
        const std::vector<uint8_t> data{
            makeDamagedData(random, serializeFrame(source))};
        rapidpixel::Frame frame{};
        bool isAccepted{!isTooLarge(data)};
        if (isAccepted)
        {
            isAccepted = deserializeFrame(frame, data);
        }
        if (!isAccepted)
        {
            ++rejectedNumber;
            if (!checkEmpty(frame, rapidpixel::Fourcc::YUV24,
                            "Rejected data"))
            {
                return false;
            }
        }
        else
        {
            ++acceptedNumber;
            if (serializeFrame(frame) != data)
            {
                return fail("The frame gives other data");
            }
        }
    }
    std::cout << "Accepted: " << acceptedNumber << ", rejected: "
              << rejectedNumber << std::endl;
    return (acceptedNumber > 0) && (rejectedNumber > 0);
}



/// User data test: a frame which uses the data of the user does not own it.
/// The data is neither changed nor released if the frame gets other data or is
/// destroyed.
[[nodiscard]] bool userDataTest()
{
    using rapidpixel::Fourcc;
    const Attributes userAttributes{4, 4, Fourcc::GRAY, 16, 5, 6};
    const std::vector<uint8_t> expected{makeData(TINY_SIZE)};
    std::vector<uint8_t> userData{expected};
    rapidpixel::Frame source{2, 2, Fourcc::BGR24};
    fillData(source, size_t{1U});
    const Attributes attributes{readAttributes(source)};
    const std::vector<uint8_t> data{
        readData(source, static_cast<size_t>(source.size))};

    // The frame gets the data of another frame with another pixel format.
    rapidpixel::Frame assigned{};
    setView(assigned, userAttributes, userData.data());
    assigned = source;
    rapidpixel::Frame clone{};
    setView(clone, userAttributes, userData.data());
    source.cloneTo(clone);
    rapidpixel::Frame deserialized{};
    setView(deserialized, userAttributes, userData.data());
    const bool isRead{deserializeFrame(deserialized, serializeFrame(source))};
    const bool isAssigned{
        checkFrame(assigned, attributes, data, "Assignment to user data")};
    const bool isCloned{
        checkFrame(clone, attributes, data, "Clone instead of user data")};
    const bool isDeserialized{checkFrame(deserialized, attributes, data,
                                         "Deserialization to user data")};
    if ((!isRead) || (!isAssigned) || (!isCloned) || (!isDeserialized))
    {
        return false;
    }

    // A frame which owned memory before uses the data until it is destroyed.
    {
        rapidpixel::Frame released{SMALL_SIDE, SMALL_SIDE, Fourcc::GRAY};
        released.release();
        setView(released, userAttributes, userData.data());
    }
    if (userData != expected)
    {
        return fail("The data of the user is changed");
    }
    return true;
}



/// Replaced pointer test: a program sets the pointer of a frame which owns
/// memory to nullptr and back, for example to skip the data in a call.
[[nodiscard]] bool replacedPointerTest()
{
    rapidpixel::Frame frame{4, 4, rapidpixel::Fourcc::GRAY};
    fillData(frame);
    frame.frameId = FRAME_ID;
    const Attributes attributes{readAttributes(frame)};
    uint8_t* const pointer{frame.data};
    frame.data = nullptr;
    int32_t size{SIZE_BEFORE_CALL};
    std::vector<uint8_t> buffer(static_cast<size_t>(HEADER_SIZE), FILL_BYTE);
    frame.serialize(buffer.data(), size);
    frame.data = pointer;
    if (size != HEADER_SIZE)
    {
        return fail("A frame without a pointer is not serialized as a header");
    }
    return checkFrame(frame, attributes, makeData(TINY_SIZE),
                      "Frame with the pointer again");
}



/// Run the tests of the constructors and of the copy operations. Returns
/// true if all tests passed.
[[nodiscard]] bool runCopyTests()
{
    bool passed{true};
    passed = runTest("FOURCC test", &fourccTest) && passed;
    passed = runTest("Default constructor test", &defaultConstructorTest) &&
             passed;
    passed = runTest("Constructor test", &constructorTest) && passed;
    passed = runTest("Constructor with data test", &constructorDataTest) &&
             passed;
    passed = runTest("Constructor with ignored data test",
                     &constructorIgnoredDataTest) && passed;
    passed = runTest("Constructor with not valid parameters test",
                     &constructorNotValidTest) && passed;
    passed = runTest("Constructor of a frame without pixels test",
                     &constructorNoPixelsTest) && passed;
    passed = runTest("Copy test", &copyTest) && passed;
    passed = runTest("Copy into existing memory test",
                     &copyToExistingMemoryTest) && passed;
    passed = runTest("Copy into new memory test", &copyToNewMemoryTest) &&
             passed;
    passed = runTest("Copy of user data test", &copyUserDataTest) && passed;
    passed = runTest("Copy without data test", &copyWithoutDataTest) && passed;
    passed = runTest("Copy of an empty frame test", &copyEmptyFrameTest) &&
             passed;
    passed = runTest("Copy into a clone test", &copyToCloneTest) && passed;
    passed = runTest("Copy to itself test", &copyToItselfTest) && passed;
    passed = runTest("Copy inside of one memory test",
                     &copyOverlappingDataTest) && passed;
    passed = runTest("Copy of a part of the own memory test",
                     &copyOwnPartTest) && passed;
    return passed;
}



/// Run the tests of the clones, of the comparison and of the release.
/// Returns true if all tests passed.
[[nodiscard]] bool runCloneTests()
{
    bool passed{true};
    passed = runTest("Clone test", &cloneTest) && passed;
    passed = runTest("Clone of a clone test", &cloneOfCloneTest) && passed;
    passed = runTest("Clone of an empty frame test", &cloneEmptyFrameTest) &&
             passed;
    passed = runTest("Compare test", &compareTest) && passed;
    passed = runTest("Compare of large frames test",
                     &compareLargeFramesTest) && passed;
    passed = runTest("Compare without data test", &compareWithoutDataTest) &&
             passed;
    passed = runTest("Release test", &releaseTest) && passed;
    passed = runTest("User data test", &userDataTest) && passed;
    passed = runTest("Replaced pointer test", &replacedPointerTest) && passed;
    return passed;
}



/// Run the tests of the serialization. Returns true if all tests passed.
[[nodiscard]] bool runSerializationTests()
{
    bool passed{true};
    passed = runTest("Serialized format test", &serializedFormatTest) &&
             passed;
    passed = runTest("Serialization test", &serializationTest) && passed;
    passed = runTest("Serialization without data test",
                     &serializationWithoutDataTest) && passed;
    passed = runTest("Serialization of a too large frame test",
                     &serializationTooLargeTest) && passed;
    passed = runTest("Deserialization of not valid data test",
                     &deserializationNotValidDataTest) && passed;
    passed = runTest("Deserialization of not valid fields test",
                     &deserializationNotValidFieldsTest) && passed;
    passed = runTest("Deserialization of large frames test",
                     &deserializationLargeFrameTest) && passed;
    passed = runTest("Deserialization into existing memory test",
                     &deserializationToExistingMemoryTest) && passed;
    passed = runTest("Deserialization into new memory test",
                     &deserializationToNewMemoryTest) && passed;
    passed = runTest("Deserialization from the own memory test",
                     &deserializationFromOwnMemoryTest) && passed;
    passed = runTest("Damaged data test", &damagedDataTest) && passed;
    return passed;
}



/// Run all tests. Returns true if all tests passed.
[[nodiscard]] bool runTests()
{
    std::cout << "Test for Frame" << std::endl << std::endl;

    bool passed{true};
    passed = runCopyTests() && passed;
    passed = runCloneTests() && passed;
    passed = runSerializationTests() && passed;
    passed = runTest("Version test", &versionTest) && passed;

    return passed;
}



/// Run the application and report an exception. Returns true if all tests
/// passed.
[[nodiscard]] bool run()
{
    bool passed{false};
    try
    {
        passed = runTests();
    }
    catch (const std::exception& error)
    {
        std::cout << "Exception: " << error.what() << std::endl;
    }
    return passed;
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
