#include "Frame.h"
#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstring>
#include <new>
#include <string>
#include "FrameVersion.h"



namespace
{
/// Largest data size of a frame, bytes: the size is stored in int32_t.
constexpr int32_t MAX_DATA_SIZE{INT_MAX};
/// Result of the calculation of a data size which is not valid.
constexpr int64_t NOT_VALID_SIZE{-1};

/// First byte of the serialized data: the major version of the format. The
/// version of the format is not the version of the library: it changes only
/// if the layout of the serialized data changes.
constexpr uint8_t FORMAT_MAJOR_VERSION{5U};
/// Second byte of the serialized data: the minor version of the format.
constexpr uint8_t FORMAT_MINOR_VERSION{0U};
/// Position of the width in the serialized data.
constexpr int32_t WIDTH_POS{2};
/// Position of the height in the serialized data.
constexpr int32_t HEIGHT_POS{6};
/// Position of the FOURCC code in the serialized data.
constexpr int32_t FOURCC_POS{10};
/// Position of the data size in the serialized data.
constexpr int32_t SIZE_POS{14};
/// Position of the frame ID in the serialized data.
constexpr int32_t FRAME_ID_POS{18};
/// Position of the source ID in the serialized data.
constexpr int32_t SOURCE_ID_POS{22};
/// Size of the header of the serialized data, bytes: the data of the frame
/// follows it.
constexpr int32_t HEADER_SIZE{26};
/// Size of a number in the serialized data, bytes.
constexpr size_t NUMBER_SIZE{sizeof(int32_t)};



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
    size = static_cast<int32_t>(memorySize);

    // The data of the user is copied if it fits in the memory, the rest of the
    // memory is filled with zeros.
    const bool isDataCopied{(frameData != nullptr) && (dataSize >= 0) &&
                            (dataSize <= size)};
    const int32_t copySize{isDataCopied ? dataSize : 0};
    if (size > 0)
    {
        data = new uint8_t[static_cast<size_t>(size)];
        m_isAllocated = true;
        if (copySize > 0)
        {
            memcpy(data, frameData, static_cast<size_t>(copySize));
        }
        memset(data + copySize, 0, static_cast<size_t>(size - copySize));
    }

    // The size of the data of the user is the data size of the frame.
    if (isDataCopied)
    {
        size = dataSize;
    }
    width = newWidth;
    height = newHeight;
    fourcc = pixelFormat;
}



rapidpixel::Frame::~Frame()
{
    if (m_isAllocated)
    {
        delete[] data;
    }
}



rapidpixel::Frame::Frame(Frame& src)
{
    // The new frame is empty: the operator allocates memory for the copy.
    *this = src;
}



rapidpixel::Frame& rapidpixel::Frame::operator=(const Frame& src) &
{
    if (this == &src)
    {
        return *this;
    }

    const int32_t srcSize{std::max(src.size, 0)};
    const int32_t copySize{(src.data != nullptr) ? srcSize : 0};

    // The data size of this frame is the number of the bytes of its memory
    // which can be used.
    const bool isMemoryUsed{
        (data != nullptr) && (width == src.width) && (height == src.height) &&
        (fourcc == src.fourcc) && (srcSize <= size)};
    if (isMemoryUsed)
    {
        // The source can be a part of the memory.
        if ((copySize > 0) && (data != src.data))
        {
            memmove(data, src.data, static_cast<size_t>(copySize));
        }
    }
    else
    {
        // The memory is not smaller than the data: the data size can be larger
        // than the size of the pixel format. The new memory is filled before
        // the old one is released: the source can be a part of the old memory,
        // and this frame is not changed if the allocation fails.
        const int64_t memorySize{std::max<int64_t>(
                calculateDataSize(src.fourcc, src.width, src.height),
                srcSize)};
        uint8_t* newData{nullptr};
        if (memorySize > 0)
        {
            newData = new uint8_t[static_cast<size_t>(memorySize)];
            if (copySize > 0)
            {
                memcpy(newData, src.data, static_cast<size_t>(copySize));
            }
            memset(newData + copySize, 0,
                   static_cast<size_t>(memorySize - copySize));
        }
        if (m_isAllocated)
        {
            delete[] data;
        }
        data = newData;
        m_isAllocated = (newData != nullptr);
        width = src.width;
        height = src.height;
        fourcc = src.fourcc;
    }

    size = srcSize;
    frameId = src.frameId;
    sourceId = src.sourceId;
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

    return memcmp(data, src.data, static_cast<size_t>(size)) == 0;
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
        if (dst.m_isAllocated)
        {
            delete[] dst.data;
        }
        dst.m_isAllocated = false;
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
    if (m_isAllocated)
    {
        delete[] data;
        m_isAllocated = false;
    }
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

    serializedData[0U] = FORMAT_MAJOR_VERSION;
    serializedData[1U] = FORMAT_MINOR_VERSION;
    memcpy(&serializedData[WIDTH_POS], &width, NUMBER_SIZE);
    memcpy(&serializedData[HEIGHT_POS], &height, NUMBER_SIZE);
    memcpy(&serializedData[FOURCC_POS], &fourcc, NUMBER_SIZE);
    memcpy(&serializedData[SIZE_POS], &dataSize, NUMBER_SIZE);
    memcpy(&serializedData[FRAME_ID_POS], &frameId, NUMBER_SIZE);
    memcpy(&serializedData[SOURCE_ID_POS], &sourceId, NUMBER_SIZE);
    if (dataSize > 0)
    {
        memcpy(&serializedData[HEADER_SIZE], data,
               static_cast<size_t>(dataSize));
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
    if ((serializedData[0U] != FORMAT_MAJOR_VERSION) ||
        (serializedData[1U] != FORMAT_MINOR_VERSION))
    {
        return false;
    }

    // Read the attributes. The frame is changed after all of them are checked.
    int32_t newWidth{0};
    int32_t newHeight{0};
    Fourcc newFourcc{Fourcc::YUV24};
    int32_t newSize{0};
    int32_t newFrameId{0};
    int32_t newSourceId{0};
    memcpy(&newWidth, &serializedData[WIDTH_POS], NUMBER_SIZE);
    memcpy(&newHeight, &serializedData[HEIGHT_POS], NUMBER_SIZE);
    memcpy(&newFourcc, &serializedData[FOURCC_POS], NUMBER_SIZE);
    memcpy(&newSize, &serializedData[SIZE_POS], NUMBER_SIZE);
    memcpy(&newFrameId, &serializedData[FRAME_ID_POS], NUMBER_SIZE);
    memcpy(&newSourceId, &serializedData[SOURCE_ID_POS], NUMBER_SIZE);
    const int64_t formatSize{
        calculateDataSize(newFourcc, newWidth, newHeight)};
    if ((formatSize < 0) || (newSize != (serializedSize - HEADER_SIZE)))
    {
        return false;
    }

    // The serialized data can be a part of the memory of this frame.
    const uint8_t* const frameData{&serializedData[HEADER_SIZE]};
    const bool isMemoryUsed{
        (data != nullptr) && (width == newWidth) && (height == newHeight) &&
        (fourcc == newFourcc) && (newSize <= size)};
    if (isMemoryUsed)
    {
        if (newSize > 0)
        {
            memmove(data, frameData, static_cast<size_t>(newSize));
        }
    }
    else
    {
        // The new memory is filled before the old one is released. The frame
        // is not changed if the allocation fails.
        const int64_t memorySize{std::max<int64_t>(formatSize, newSize)};
        uint8_t* newData{nullptr};
        if (memorySize > 0)
        {
            newData = new (std::nothrow)
                uint8_t[static_cast<size_t>(memorySize)];
            if (newData == nullptr)
            {
                return false;
            }
            if (newSize > 0)
            {
                memcpy(newData, frameData, static_cast<size_t>(newSize));
            }
            memset(newData + newSize, 0,
                   static_cast<size_t>(memorySize - newSize));
        }
        if (m_isAllocated)
        {
            delete[] data;
        }
        data = newData;
        m_isAllocated = (newData != nullptr);
    }

    width = newWidth;
    height = newHeight;
    fourcc = newFourcc;
    size = newSize;
    frameId = newFrameId;
    sourceId = newSourceId;
    return true;
}
