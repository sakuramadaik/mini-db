#include "storage/page_manager.h"

#include <string.h>

/*
 * 4バイトの整数をリトルエンディアンで格納する。
 */
static void write_u32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
    p[2] = (uint8_t)(value >> 16);
    p[3] = (uint8_t)(value >> 24);
}

/*
 * リトルエンディアンの4バイト整数を取得する。
 */
static uint32_t read_u32(const uint8_t *p)
{
    return
        (uint32_t)p[0] |
        ((uint32_t)p[1] << 8) |
        ((uint32_t)p[2] << 16) |
        ((uint32_t)p[3] << 24);
}

/*
 * スロットのページ内オフセットを計算する。
 */
static uint32_t slot_offset(SlotId slot_id)
{
    return PAGE_HEADER_SIZE + slot_id * SLOT_SIZE;
}

/*
 * ページを初期化する。
 */
void page_init(Page *page, PageId page_id)
{
    memset(page->data, 0, PAGE_SIZE);

    write_u32(page->data, page_id);
    write_u32(page->data + 4, 0);
}

/*
 * ページIDを取得する。
 */
PageId page_get_id(const Page *page)
{
    return read_u32(page->data);
}

/*
 * 使用中レコード数を取得する。
 */
uint32_t page_get_record_count(const Page *page)
{
    return read_u32(page->data + 4);
}

/*
 * 使用中レコード数を設定する。
 */
static void set_record_count(
    Page *page,
    uint32_t count
)
{
    write_u32(page->data + 4, count);
}

/*
 * 空きスロットにレコードを追加する。
 *
 * 戻り値:
 * 0 : 成功
 * 1 : 空きスロットなし
 */
int page_insert(
    Page *page,
    const Record *record,
    SlotId *slot_id
)
{
    for (SlotId i = 0; i < MAX_SLOTS; i++) {

        uint8_t *slot =
            page->data + slot_offset(i);

        if (slot[0] == 0) {

            slot[0] = 1;

            write_u32(slot + 1, record->id);
            write_u32(slot + 5, record->code);

            set_record_count(
                page,
                page_get_record_count(page) + 1
            );

            *slot_id = i;

            return 0;
        }
    }

    return 1;
}

/*
 * 指定されたスロットからレコードを取得する。
 *
 * 戻り値:
 * 0 : 成功
 * 1 : レコードなし
 * -1: 不正なスロットID
 */
int page_read(
    const Page *page,
    SlotId slot_id,
    Record *record
)
{
    if (slot_id >= MAX_SLOTS) {
        return -1;
    }

    const uint8_t *slot =
        page->data + slot_offset(slot_id);

    if (slot[0] == 0) {
        return 1;
    }

    record->id = read_u32(slot + 1);
    record->code = read_u32(slot + 5);

    return 0;
}

/*
 * 指定されたレコードを更新する。
 */
int page_update(
    Page *page,
    SlotId slot_id,
    const Record *record
)
{
    if (slot_id >= MAX_SLOTS) {
        return -1;
    }

    uint8_t *slot =
        page->data + slot_offset(slot_id);

    if (slot[0] == 0) {
        return 1;
    }

    write_u32(slot + 1, record->id);
    write_u32(slot + 5, record->code);

    return 0;
}

/*
 * 指定されたレコードを削除する。
 */
int page_delete(
    Page *page,
    SlotId slot_id
)
{
    if (slot_id >= MAX_SLOTS) {
        return -1;
    }

    uint8_t *slot =
        page->data + slot_offset(slot_id);

    if (slot[0] == 0) {
        return 1;
    }

    memset(slot, 0, SLOT_SIZE);

    set_record_count(
        page,
        page_get_record_count(page) - 1
    );

    return 0;
}