#ifndef JUI_RENDER_IMAGES_INTERNAL_H
#define JUI_RENDER_IMAGES_INTERNAL_H

#include "render/images/images.h"

enum { images_none = images_capacity, images_no_shelf = images_shelf_capacity, images_waste_limit = 2 };

uint32_t images_free_entry(const struct images_pool *pool);
uint32_t images_fitting_shelf(const struct images_pool *pool, struct images_size slot);
uint32_t images_new_shelf(struct images_pool *pool, struct images_size slot);
bool images_trim(struct images_pool *pool);
uint32_t images_evict_shelf(struct images_pool *pool, struct images_size slot);
void images_evict_any(struct images_pool *pool);

#endif
