#include "Frame.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <new>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include "FrameVersion.h"



namespace
{
/// Largest data size of a frame, bytes: the size is stored in int32_t.
constexpr int32_t MAX_DATA_SIZE{std::numeric_limits<int32_t>::max()};
/// Result of the calculation of a data size which is not valid.
constexpr int64_t NOT_VALID_SIZE{-1};
/// Largest memory of a frame which is allocated for serialized data of any
/// size, bytes: the memory of a compressed frame with 8192 x 8192 pixels.
constexpr int64_t MEMORY_SIZE_LIMIT{268435456};
/// Number of the bytes of larger memory for which the serialized data must
/// have one byte.
constexpr int64_t MEMORY_BYTES_PER_DATA_BYTE{1024};

/// Number of bits in a byte.
constexpr uint32_t BITS_IN_BYTE{8U};
/// Bits of one byte in a 32-bit value.
constexpr uint32_t BYTE_MASK{0xFFU};
/// Number of bytes which are compared before the result is checked.
constexpr size_t COMPARE_BLOCK_SIZE{1024U};

/// First byte of the serialized data: the major version of the format. The
/// version of the format is not the version of the library: it changes only
/// if the layout of the serialized data changes.
constexpr uint32_t FORMAT_MAJOR_VERSION{5U};
/// Second byte of the serialized data: the minor version of the format.
constexpr uint32_t FORMAT_MINOR_VERSION{0U};
/// Position of the major version of the format in the serialized data.
constexpr size_t MAJOR_POS{0U};
/// Position of the minor version of the format in the serialized data.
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
/// Position of the data of the frame in the serialized data.
constexpr size_t DATA_POS{26U};
/// Size of the header of the serialized data, bytes.
constexpr int32_t HEADER_SIZE{26};

/// Number of the pixel formats.
constexpr size_t FORMATS_NUMBER{13U};
/// All pixel formats.
constexpr std::array<rapidpixel::Fourcc, FORMATS_NUMBER> FORMATS{
    {rapidpixel::Fourcc::RGB24, rapidpixel::Fourcc::BGR24,
     rapidpixel::Fourcc::YUYV, rapidpixel::Fourcc::UYVY,
     rapidpixel::Fourcc::GRAY, rapidpixel::Fourcc::YUV24,
     rapidpixel::Fourcc::NV12, rapidpixel::Fourcc::NV21,
     rapidpixel::Fourcc::YU12, rapidpixel::Fourcc::YV12,
     rapidpixel::Fourcc::JPEG, rapidpixel::Fourcc::H264,
     rapidpixel::Fourcc::HEVC}};



/// Calculate the size of the data in the pixel format, bytes. Returns
/// NOT_VALID_SIZE if the pixel format is unknown, the width or the height is
/// negative or the size does not fit in int32_t.
[[nodiscard]] int64_t calculateDataSize(
        rapidpixel::Fourcc fourcc, int32_t width, int32_t height) noexcept
{
    using rapidpixel::Fourcc;

    // Every pixel format needs at least one byte per pixel. The product of
    // two values of int32_t fits in int64_t.
    const int64_t longWidth{width};
    const int64_t longHeight{height};
    const int64_t pixelsNumber{longWidth * longHeight};
    if ((width < 0) || (height < 0) || (pixelsNumber > MAX_DATA_SIZE))
    {
        return NOT_VALID_SIZE;
    }

    int64_t dataSize{NOT_VALID_SIZE};
    switch (fourcc)
    {
    case Fourcc::RGB24:
    case Fourcc::BGR24:
    case Fourcc::YUV24:
        dataSize = pixelsNumber * 3;
        break;

    case Fourcc::NV12:
    case Fourcc::NV21:
    case Fourcc::YU12:
    case Fourcc::YV12:
        // The number of the lines with chroma is rounded down.
        dataSize = pixelsNumber + (longWidth * (longHeight / 2));
        break;

    case Fourcc::YUYV:
    case Fourcc::UYVY:
        dataSize = pixelsNumber * 2;
        break;

    case Fourcc::GRAY:
        dataSize = pixelsNumber;
        break;

    case Fourcc::JPEG:
    case Fourcc::H264:
    case Fourcc::HEVC:
        // The largest size of the compressed data.
        dataSize = pixelsNumber * 4;
        break;

    default:
        // Unknown pixel format: the size is not valid.
        break;
    }

    return (dataSize > MAX_DATA_SIZE) ? NOT_VALID_SIZE : dataSize;
}



/// Find the pixel format with the FOURCC code. Returns false if the code is
/// unknown.
[[nodiscard]] bool findFormat(
        int32_t code, rapidpixel::Fourcc& fourcc) noexcept
{
    for (const rapidpixel::Fourcc format : FORMATS)
    {
        if (static_cast<int32_t>(format) == code)
        {
            fourcc = format;
            return true;
        }
    }
    return false;
}



/// Copy the bytes of a value into a value of another type of the same size:
/// the conversion between a signed number and its bits. It is the only
/// function of the library with reinterpret_cast: a pointer to std::byte may
/// point to the bytes of any object.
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



/// Get a byte of the data as a 32-bit value. The position must be inside the
/// data.
[[nodiscard]] uint32_t loadByte(const uint8_t* data, size_t pos) noexcept
{
    return static_cast<uint32_t>(data[pos]);
}



/// Get a number stored in the data as 4 bytes, the least significant byte
/// first. The 4 bytes from the position must be inside the data.
[[nodiscard]] int32_t loadNumber(const uint8_t* data, size_t pos) noexcept
{
    const uint32_t bits{
        loadByte(data, pos) |
        (loadByte(data, pos + 1U) << BITS_IN_BYTE) |
        (loadByte(data, pos + 2U) << (2U * BITS_IN_BYTE)) |
        (loadByte(data, pos + 3U) << (3U * BITS_IN_BYTE))};
    return bitCast<int32_t>(bits);
}



/// Store the least significant byte of a 32-bit value in the data. The
/// position must be inside the data.
void storeByte(uint8_t* data, size_t pos, uint32_t value) noexcept
{
    data[pos] = static_cast<uint8_t>(value & BYTE_MASK);
}



/// Store a number in the data as 4 bytes, the least significant byte first.
/// The 4 bytes from the position must be inside the data.
void storeNumber(uint8_t* data, size_t pos, int32_t number) noexcept
{
    const uint32_t bits{bitCast<uint32_t>(number)};
    storeByte(data, pos, bits);
    storeByte(data, pos + 1U, bits >> BITS_IN_BYTE);
    storeByte(data, pos + 2U, bits >> (2U * BITS_IN_BYTE));
    storeByte(data, pos + 3U, bits >> (3U * BITS_IN_BYTE));
}



/// Copy bytes between two buffers which can overlap. Both buffers must have
/// the bytes.
void moveBytes(const uint8_t* source, size_t size, uint8_t* target) noexcept
{
    // The bytes are copied from the last one if the target starts inside of
    // the source: a copy from the first byte would change bytes of the source
    // which are not copied yet. std::less gives an order of all pointers, also
    // of pointers to different buffers.
    const std::less<const uint8_t*> isBefore{};
    const bool isTargetInside{
        (size > 0U) && isBefore(source, target) &&
        (!isBefore(&source[size - 1U], target))};
    if (isTargetInside)
    {
        for (size_t i{size}; i > 0U; --i)
        {
            target[i - 1U] = source[i - 1U];
        }
    }
    else
    {
        static_cast<void>(std::copy_n(source, size, target));
    }
}



/// Check if the bytes of two buffers are equal. Both buffers must have the
/// bytes.
[[nodiscard]] bool areBytesEqual(
        const uint8_t* first, const uint8_t* second, size_t size) noexcept
{
    // The differences of a block are collected without a condition: the
    // compiler makes a loop of it which works with many bytes at once.
    for (size_t pos{0U}; pos < size; pos += COMPARE_BLOCK_SIZE)
    {
        const size_t blockEnd{pos + std::min(COMPARE_BLOCK_SIZE, size - pos)};
        uint8_t difference{0U};
        for (size_t i{pos}; i < blockEnd; ++i)
        {
            const uint32_t bits{loadByte(first, i) ^ loadByte(second, i)};
            difference = static_cast<uint8_t>(
                    static_cast<uint32_t>(difference) | bits);
        }
        if (difference != 0U)
        {
            return false;
        }
    }
    return true;
}



/// Make memory with a copy of the data. The bytes behind the data are 0. The
/// memory must not be smaller than the data. The pointer to the data is not
/// used if its size is 0.
[[nodiscard]] std::vector<uint8_t> makeMemory(
        size_t memorySize, const uint8_t* data, size_t dataSize)
{
    std::vector<uint8_t> memory(memorySize);
    if (dataSize > 0U)
    {
        static_cast<void>(std::copy_n(data, dataSize, memory.begin()));
    }
    return memory;
}
}



rapidpixel::Frame::Frame(
        int32_t frameWidth, int32_t frameHeight, Fourcc pixelFormat,
        int32_t dataSize, uint8_t* frameData)
{
    // A frame without pixels has no width and no height.
    const bool hasPixels{(frameWidth != 0) && (frameHeight != 0)};
    const int32_t newWidth{hasPixels ? frameWidth : 0};
    const int32_t newHeight{hasPixels ? frameHeight : 0};

    // The frame stays empty if its parameters are not valid.
    const int64_t memorySize{
        calculateDataSize(pixelFormat, newWidth, newHeight)};
    if (memorySize < 0)
    {
        return;
    }

    // The data of the user is copied if it fits in the memory: its size is
    // the data size of the frame.
    const bool isDataCopied{(frameData != nullptr) && (dataSize >= 0) &&
                            (dataSize <= memorySize)};
    const size_t copySize{
        isDataCopied ? static_cast<size_t>(dataSize) : size_t{0U}};
    m_memory = makeMemory(static_cast<size_t>(memorySize), frameData, copySize);

    width = newWidth;
    height = newHeight;
    fourcc = pixelFormat;
    // The size of the memory fits in int32_t: calculateDataSize(...) checks it.
    size = isDataCopied ? dataSize : static_cast<int32_t>(memorySize);
    data = m_memory.empty() ? nullptr : m_memory.data();
}



rapidpixel::Frame::~Frame()
{
    release();
}



rapidpixel::Frame::Frame(Frame& src)
{
    // The new frame is empty: the operator allocates memory for the copy.
    *this = src;
}



rapidpixel::Frame& rapidpixel::Frame::operator=(const Frame& src) &
{
    if (this != &src)
    {
        copyFrame(src, src.data);
    }
    return *this;
}



std::string rapidpixel::Frame::getVersion()
{
    return std::string{FRAME_VERSION};
}



bool rapidpixel::Frame::operator==(Frame& src)
{
    const bool areAttributesEqual{
        (width == src.width) && (height == src.height) &&
        (fourcc == src.fourcc) && (size == src.size) &&
        (frameId == src.frameId) && (sourceId == src.sourceId)};
    if (!areAttributesEqual)
    {
        return false;
    }

    // Two frames with the same data are equal, for example a frame and its
    // clone. Data without bytes is not compared.
    if ((data == src.data) || (size <= 0))
    {
        return true;
    }

    // A frame which has a data size and no data is not equal to a frame with
    // data.
    if ((data == nullptr) || (src.data == nullptr))
    {
        return false;
    }

    return areBytesEqual(data, src.data, static_cast<size_t>(size));
}



bool rapidpixel::Frame::operator!=(Frame& src)
{
    return !(*this == src);
}



void rapidpixel::Frame::cloneTo(Frame& dst)
{
    if (this == &dst)
    {
        return;
    }

    // The output frame releases its memory. If this frame is a clone of the
    // output frame, the output frame stays the owner of the data.
    if (dst.data != data)
    {
        dst.release();
    }

    dst.width = width;
    dst.height = height;
    dst.fourcc = fourcc;
    dst.size = size;
    dst.frameId = frameId;
    dst.sourceId = sourceId;
    dst.data = data;
}



void rapidpixel::Frame::release() noexcept
{
    // The memory is released when the old vector is destroyed.
    m_memory = std::vector<uint8_t>{};
    data = nullptr;
    width = 0;
    height = 0;
    size = 0;
    frameId = 0;
    sourceId = 0;
}



void rapidpixel::Frame::serialize(
        uint8_t* serializedData, int32_t& serializedSize) const
{
    // A frame without data is serialized without data. The size is read
    // before the output size is set: the user can give the field of the frame.
    const int32_t dataSize{((data != nullptr) && (size > 0)) ? size : 0};
    serializedSize = 0;
    if ((serializedData == nullptr) ||
        (dataSize > (MAX_DATA_SIZE - HEADER_SIZE)))
    {
        return;
    }

    storeByte(serializedData, MAJOR_POS, FORMAT_MAJOR_VERSION);
    storeByte(serializedData, MINOR_POS, FORMAT_MINOR_VERSION);
    storeNumber(serializedData, WIDTH_POS, width);
    storeNumber(serializedData, HEIGHT_POS, height);
    storeNumber(serializedData, FOURCC_POS, static_cast<int32_t>(fourcc));
    storeNumber(serializedData, SIZE_POS, dataSize);
    storeNumber(serializedData, FRAME_ID_POS, frameId);
    storeNumber(serializedData, SOURCE_ID_POS, sourceId);
    if (dataSize > 0)
    {
        static_cast<void>(std::copy_n(data, static_cast<size_t>(dataSize),
                                      &serializedData[DATA_POS]));
    }
    serializedSize = HEADER_SIZE + dataSize;
}



bool rapidpixel::Frame::deserialize(
        uint8_t* serializedData, int32_t serializedSize)
{
    // Check that the header is complete and has the known version.
    if ((serializedData == nullptr) || (serializedSize < HEADER_SIZE))
    {
        return false;
    }
    if ((loadByte(serializedData, MAJOR_POS) != FORMAT_MAJOR_VERSION) ||
        (loadByte(serializedData, MINOR_POS) != FORMAT_MINOR_VERSION))
    {
        return false;
    }

    // Read the attributes. The frame is changed after all of them are checked.
    Frame header{};
    header.width = loadNumber(serializedData, WIDTH_POS);
    header.height = loadNumber(serializedData, HEIGHT_POS);
    header.size = loadNumber(serializedData, SIZE_POS);
    header.frameId = loadNumber(serializedData, FRAME_ID_POS);
    header.sourceId = loadNumber(serializedData, SOURCE_ID_POS);
    if (!findFormat(loadNumber(serializedData, FOURCC_POS), header.fourcc))
    {
        return false;
    }
    const int64_t memorySize{
        calculateDataSize(header.fourcc, header.width, header.height)};
    if (memorySize < 0)
    {
        return false;
    }
    if (header.size != (serializedSize - HEADER_SIZE))
    {
        return false;
    }

    // The memory is allocated for the width and the height of the header. A
    // few bytes of data must not make the program allocate gigabytes.
    const int64_t dataSize{header.size};
    if ((memorySize > MEMORY_SIZE_LIMIT) &&
        (memorySize > (dataSize * MEMORY_BYTES_PER_DATA_BYTE)))
    {
        return false;
    }

    // The buffer has no byte behind the header if the frame has no data.
    const uint8_t* const frameData{
        (header.size > 0) ? &serializedData[DATA_POS] : nullptr};
    try
    {
        copyFrame(header, frameData);
    }
    catch (const std::bad_alloc&)
    {
        return false;
    }
    return true;
}



void rapidpixel::Frame::copyFrame(const Frame& src, const uint8_t* srcData)
{
    const int32_t srcSize{std::max(src.size, 0)};
    const size_t copySize{
        (srcData != nullptr) ? static_cast<size_t>(srcSize) : size_t{0U}};

    // The data size of this frame is the number of the bytes of its memory
    // which can be used.
    const bool isMemoryUsed{
        (data != nullptr) && (width == src.width) && (height == src.height) &&
        (fourcc == src.fourcc) && (srcSize <= size)};
    if (isMemoryUsed)
    {
        // The source can be a part of the memory.
        if ((copySize > 0U) && (data != srcData))
        {
            moveBytes(srcData, copySize, data);
        }
    }
    else
    {
        // The memory is not smaller than the data: the data size can be larger
        // than the size of the pixel format. The new memory is filled before
        // the old one is released: the source can be a part of the old memory,
        // and this frame is not changed if the allocation fails.
        const int64_t minMemorySize{srcSize};
        const int64_t memorySize{std::max(
                calculateDataSize(src.fourcc, src.width, src.height),
                minMemorySize)};
        // A frame which owns its data gives its whole memory at once: this
        // is faster, because makeMemory(...) fills the memory with zeros first.
        const size_t newSize{static_cast<size_t>(memorySize)};
        const bool isWholeMemoryCopied{
            (srcData == src.m_memory.data()) &&
            (copySize == newSize) && (src.m_memory.size() == newSize)};
        std::vector<uint8_t> memory{};
        if (isWholeMemoryCopied)
        {
            memory = src.m_memory;
        }
        else
        {
            memory = makeMemory(newSize, srcData, copySize);
        }
        m_memory = std::move(memory);
        data = m_memory.empty() ? nullptr : m_memory.data();
        width = src.width;
        height = src.height;
        fourcc = src.fourcc;
    }

    size = srcSize;
    frameId = src.frameId;
    sourceId = src.sourceId;
}
