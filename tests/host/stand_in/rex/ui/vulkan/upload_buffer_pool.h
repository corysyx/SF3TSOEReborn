// Stands in for the toolkit's pool of pages that carry data to the graphics card: the same members in the same order, and its rule that
// video/large_pictures_pool.cpp is about: a piece that is larger than a page isn't given out, and every page counts as page_size_ large.
// tests/vulkan runs the same with the toolkit's own pool on a real Vulkan.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

typedef struct VkBuffer_T* VkBuffer;
typedef uint64_t VkDeviceSize;
typedef uint32_t VkBufferUsageFlags;
enum : uint32_t { VK_BUFFER_USAGE_TRANSFER_SRC_BIT = 1, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT = 0x10 };

namespace rex::ui {

class GraphicsUploadBufferPool {
public:
    static constexpr size_t kDefaultPageSize = size_t(2) << 20;
    virtual ~GraphicsUploadBufferPool()
    {
        for (Page* list : {writable_first_, submitted_first_})
            while (list) {
                Page* const next = list->next_;
                delete list;
                list = next;
            }
    }
    size_t pages() const { return pages_; }

protected:
    struct Page {
        virtual ~Page() = default;
        uint64_t last_submission_index_ = 0;
        Page* next_ = nullptr;
        std::vector<uint8_t> memory;
    };
    explicit GraphicsUploadBufferPool(size_t page_size) : page_size_(page_size) {}
    Page* Request(uint64_t submission, size_t size, size_t alignment, size_t& offset_out)
    {
        size = (size + alignment - 1) / alignment * alignment;
        if (size > page_size_) return nullptr;
        size_t used = (current_page_used_ + alignment - 1) / alignment * alignment;
        if (!writable_first_ || used + size > page_size_) {
            if (writable_first_) {  // full: it waits for the graphics card
                Page* const full = writable_first_;
                writable_first_ = full->next_;
                full->next_ = submitted_first_;
                submitted_first_ = full;
            }
            if (!writable_first_) {
                writable_first_ = new Page;
                writable_first_->memory.resize(page_size_);
                ++pages_;
            }
            used = 0;
        }
        writable_first_->last_submission_index_ = submission;
        offset_out = used;
        current_page_used_ = used + size;
        return writable_first_;
    }

    size_t page_size_;
    Page* writable_first_ = nullptr;
    Page* writable_last_ = nullptr;
    Page* submitted_first_ = nullptr;
    Page* submitted_last_ = nullptr;
    size_t current_page_used_ = 0;
    size_t current_page_flushed_ = 0;

private:
    size_t pages_ = 0;
};

namespace vulkan {

class VulkanDevice;

class VulkanUploadBufferPool : public GraphicsUploadBufferPool {
public:
    VulkanUploadBufferPool(const VulkanDevice*, VkBufferUsageFlags, size_t page_size = kDefaultPageSize) : GraphicsUploadBufferPool(page_size) {}
    uint8_t* Request(uint64_t submission, size_t size, size_t alignment, VkBuffer& buffer_out, VkDeviceSize& offset_out)
    {
        size_t offset = 0;
        Page* const page = GraphicsUploadBufferPool::Request(submission, size, alignment, offset);
        if (!page) return nullptr;
        buffer_out = reinterpret_cast<VkBuffer>(page);
        offset_out = offset;
        return page->memory.data() + offset;
    }
};

}  // namespace vulkan
}  // namespace rex::ui
