#include "storage/record_manager.h"

/*
 * Record Managerを初期化する。
 */
void record_manager_init(
    RecordManager *rm,
    DiskManager *disk
)
{
    rm->disk = disk;
}

/*
 * 主キーを指定してレコードの格納位置を検索する。
 *
 * 現段階では全ページ・全スロットを走査する。
 */
int record_find(
    RecordManager *rm,
    uint32_t id,
    RecordId *rid
)
{
    uint32_t page_count;

    if (disk_get_page_count(
            rm->disk,
            &page_count
        ) == -1) {

        return RECORD_ERROR;
    }

    Page page;
    Record record;

    for (PageId p = 0; p < page_count; p++) {

        if (disk_read_page(
                rm->disk,
                p,
                page.data
            ) == -1) {

            return RECORD_ERROR;
        }

        for (SlotId s = 0; s < MAX_SLOTS; s++) {

            if (page_read(&page, s, &record) != 0) {
                continue;
            }

            if (record.id == id) {

                rid->page_id = p;
                rid->slot_id = s;

                return RECORD_OK;
            }
        }
    }

    return RECORD_NOT_FOUND;
}

/*
 * レコードを追加する。
 */
int record_insert(
    RecordManager *rm,
    const Record *record,
    RecordId *rid
)
{
    RecordId existing;

    /* 主キーの重複確認 */
    int result = record_find(
        rm,
        record->id,
        &existing
    );

    if (result == RECORD_OK) {
        return RECORD_DUPLICATE;
    }

    if (result != RECORD_NOT_FOUND) {
        return RECORD_ERROR;
    }

    uint32_t page_count;

    if (disk_get_page_count(
            rm->disk,
            &page_count
        ) == -1) {

        return RECORD_ERROR;
    }

    Page page;
    SlotId slot_id;

    /* 既存ページから空き領域を探索する */
    for (PageId p = 0; p < page_count; p++) {

        if (disk_read_page(
                rm->disk,
                p,
                page.data
            ) == -1) {

            return RECORD_ERROR;
        }

        if (page_insert(
                &page,
                record,
                &slot_id
            ) == 0) {

            if (disk_write_page(
                    rm->disk,
                    p,
                    page.data
                ) == -1) {

                return RECORD_ERROR;
            }

            rid->page_id = p;
            rid->slot_id = slot_id;

            return RECORD_OK;
        }
    }

    /* 空き領域がなければ新規ページを割り当てる */
    PageId new_page_id;

    if (disk_allocate_page(
            rm->disk,
            &new_page_id
        ) == -1) {

        return RECORD_ERROR;
    }

    page_init(&page, new_page_id);

    if (page_insert(
            &page,
            record,
            &slot_id
        ) != 0) {

        return RECORD_ERROR;
    }

    if (disk_write_page(
            rm->disk,
            new_page_id,
            page.data
        ) == -1) {

        return RECORD_ERROR;
    }

    rid->page_id = new_page_id;
    rid->slot_id = slot_id;

    return RECORD_OK;
}

/*
 * RIDを指定してレコードを取得する。
 */
int record_read(
    RecordManager *rm,
    RecordId rid,
    Record *record
)
{
    Page page;

    if (disk_read_page(
            rm->disk,
            rid.page_id,
            page.data
        ) == -1) {

        return RECORD_ERROR;
    }

    return page_read(
        &page,
        rid.slot_id,
        record
    );
}

/*
 * 主キーを指定してCodeを更新する。
 */
int record_update(
    RecordManager *rm,
    uint32_t id,
    uint32_t new_code
)
{
    RecordId rid;

    int result = record_find(rm, id, &rid);

    if (result != RECORD_OK) {
        return result;
    }

    Page page;

    if (disk_read_page(
            rm->disk,
            rid.page_id,
            page.data
        ) == -1) {

        return RECORD_ERROR;
    }

    Record record = {
        .id = id,
        .code = new_code
    };

    if (page_update(
            &page,
            rid.slot_id,
            &record
        ) != 0) {

        return RECORD_ERROR;
    }

    if (disk_write_page(
            rm->disk,
            rid.page_id,
            page.data
        ) == -1) {

        return RECORD_ERROR;
    }

    return RECORD_OK;
}

/*
 * 主キーを指定してレコードを削除する。
 */
int record_delete(
    RecordManager *rm,
    uint32_t id
)
{
    RecordId rid;

    int result = record_find(rm, id, &rid);

    if (result != RECORD_OK) {
        return result;
    }

    Page page;

    if (disk_read_page(
            rm->disk,
            rid.page_id,
            page.data
        ) == -1) {

        return RECORD_ERROR;
    }

    if (page_delete(
            &page,
            rid.slot_id
        ) != 0) {

        return RECORD_ERROR;
    }

    if (disk_write_page(
            rm->disk,
            rid.page_id,
            page.data
        ) == -1) {

        return RECORD_ERROR;
    }

    return RECORD_OK;
}