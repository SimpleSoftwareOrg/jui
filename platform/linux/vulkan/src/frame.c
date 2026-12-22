#include <string.h>

#include "internal.h"

static const float vulkan_byte_maximum = 255.0f;

static void atlas_barrier(VkImageLayout before, VkImageLayout after, VkAccessFlags source, VkAccessFlags target) {
    VkImageMemoryBarrier barrier = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .srcAccessMask = source,
        .dstAccessMask = target,
        .oldLayout = before,
        .newLayout = after,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = vulkan.atlas.image,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
    };
    VkPipelineStageFlags source_stage = source == 0 ? VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT : VK_PIPELINE_STAGE_TRANSFER_BIT;
    VkPipelineStageFlags target_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    if (after == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        target_stage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    }
    if (before == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        source_stage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    }
    vkCmdPipelineBarrier(vulkan.commands, source_stage, target_stage, 0, 0, NULL, 0, NULL, 1, &barrier);
}

static void clear_atlas(void) {
    VkClearColorValue clear = {.float32 = {0.0f, 0.0f, 0.0f, 0.0f}};
    VkImageSubresourceRange range = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    atlas_barrier(VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, VK_ACCESS_TRANSFER_WRITE_BIT);
    vkCmdClearColorImage(vulkan.commands, vulkan.atlas.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &clear, 1, &range);
    atlas_barrier(VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
}

static void record_uploads(void) {
    if (vulkan.atlas_ready && vulkan.upload_count == 0) {
        return;
    }
    if (vulkan.atlas_ready) {
        atlas_barrier(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
    } else {
        clear_atlas();
    }
    if (vulkan.upload_count > 0) {
        vkCmdCopyBufferToImage(vulkan.commands, vulkan.staging.buffer, vulkan.atlas.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, vulkan.upload_count, vulkan.uploads);
    }
    atlas_barrier(VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT);
    vulkan.atlas_ready = true;
    vulkan.upload_count = 0;
}

static bool submit_and_wait(void) {
    VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &vulkan.commands};
    bool done = vulkan_check(vkQueueSubmit(vulkan.queue, 1, &submit, vulkan.fence), "vkQueueSubmit") &&
                vulkan_check(vkWaitForFences(vulkan.device, 1, &vulkan.fence, VK_TRUE, UINT64_MAX), "vkWaitForFences") &&
                vulkan_check(vkResetFences(vulkan.device, 1, &vulkan.fence), "vkResetFences");
    vulkan.staging_used = 0;
    return done;
}

static bool begin_commands(void) {
    VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    return vulkan_check(vkResetCommandBuffer(vulkan.commands, 0), "vkResetCommandBuffer") &&
           vulkan_check(vkBeginCommandBuffer(vulkan.commands, &begin), "vkBeginCommandBuffer");
}

bool vulkan_flush_uploads(void) {
    if (!begin_commands()) {
        return false;
    }
    record_uploads();
    return vulkan_check(vkEndCommandBuffer(vulkan.commands), "vkEndCommandBuffer") && submit_and_wait();
}

bool vulkan_renderer_atlas(const struct render_atlas *atlas, const struct render_area *texels) {
    uint32_t size = vulkan.config.atlas_size;
    if (atlas->width != size || atlas->height != size || !vulkan_area_fits(texels)) {
        return false;
    }
    size_t stride = (size_t)atlas->width * vulkan_texel_bytes;
    return vulkan_renderer_tile(atlas->texels + (size_t)texels->top * stride + (size_t)texels->left * vulkan_texel_bytes, (int32_t)stride, texels);
}

static float clear_unit(uint8_t channel, uint8_t alpha) {
    return (float)channel / vulkan_byte_maximum * ((float)alpha / vulkan_byte_maximum);
}

static void record_pass(const struct render_list *list) {
    struct render_colour colour = list->clear;
    uint32_t count = list->first + list->count;
    VkClearValue clear = {.color = {.float32 = {clear_unit(colour.red, colour.alpha), clear_unit(colour.green, colour.alpha),
                                                clear_unit(colour.blue, colour.alpha), (float)colour.alpha / vulkan_byte_maximum}}};
    VkRenderPassBeginInfo begin = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = vulkan.render_pass,
        .framebuffer = vulkan.framebuffer,
        .renderArea = {{0, 0}, {vulkan.config.width, vulkan.config.height}},
        .clearValueCount = 1,
        .pClearValues = &clear,
    };
    VkDeviceSize offset = 0;
    vkCmdBeginRenderPass(vulkan.commands, &begin, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(vulkan.commands, VK_PIPELINE_BIND_POINT_GRAPHICS, vulkan.pipeline);
    VkViewport viewport = {0.0f, 0.0f, (float)vulkan.config.width, (float)vulkan.config.height, 0.0f, 1.0f};
    VkRect2D scissor = {{0, 0}, {vulkan.config.width, vulkan.config.height}};
    vkCmdSetViewport(vulkan.commands, 0, 1, &viewport);
    vkCmdSetScissor(vulkan.commands, 0, 1, &scissor);
    vkCmdBindDescriptorSets(vulkan.commands, VK_PIPELINE_BIND_POINT_GRAPHICS, vulkan.pipeline_layout, 0, 1, &vulkan.descriptor_set, 0, NULL);
    vkCmdBindVertexBuffers(vulkan.commands, 0, 1, &vulkan.instances.buffer, &offset);
    if (count > 0) {
        vkCmdDraw(vulkan.commands, vulkan_strip_vertices, count, 0, 0);
    }
    vkCmdEndRenderPass(vulkan.commands);
}

static void record_readback(void) {
    VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {vulkan.config.width, vulkan.config.height, 1}};
    vkCmdCopyImageToBuffer(vulkan.commands, vulkan.target.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, vulkan.readback.buffer, 1, &region);
    VkMemoryBarrier to_host = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(vulkan.commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &to_host, 0, NULL, 0, NULL);
}

bool vulkan_renderer_part(const struct render_list *list) {
    uint64_t end = (uint64_t)list->first + list->count;
    if (vulkan.failed || end > vulkan.config.instance_capacity || list->surface.width != vulkan.config.width ||
        list->surface.height != vulkan.config.height) {
        return false;
    }
    uint8_t *place = (uint8_t *)vulkan.instances.mapped + (size_t)list->first * sizeof(struct render_instance);
    memcpy(place, list->items, (size_t)list->count * sizeof(struct render_instance));
    return true;
}

bool vulkan_renderer_draw(const struct render_list *list) {
    if (!vulkan_renderer_part(list) || !begin_commands()) {
        return false;
    }
    record_uploads();
    record_pass(list);
    record_readback();
    return vulkan_check(vkEndCommandBuffer(vulkan.commands), "vkEndCommandBuffer") && submit_and_wait();
}

const uint8_t *vulkan_renderer_pixels(void) {
    return vulkan.readback.mapped;
}
