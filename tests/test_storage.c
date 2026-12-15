#include <stdio.h>
#include <assert.h>
#include <errno.h>

#include "storage/disk_manager.h"
#include "storage/page_manager.h"
#include "storage/record_manager.h"

#define TEST_DB_PATH "tests/data/test.db"

int main(void)
{
    DiskManager disk;
    RecordManager rm;
    RecordId rid;
    Record found;

    /* テストデータの初期化 */
    if (remove(TEST_DB_PATH) != 0 && errno != ENOENT) {
        perror("remove");
        return 1;
    }

    /* DBファイルの作成 */
    assert(disk_open(&disk, TEST_DB_PATH) == 0);

    record_manager_init(&rm, &disk);

    /* INSERT */
    Record record = {
        .id = 100,
        .code = 200
    };

    assert(record_insert(&rm, &record, &rid) == RECORD_OK);
    printf("[PASS] INSERT\n");

    /* SELECT */
    assert(record_find(&rm, 100, &rid) == RECORD_OK);
    assert(record_read(&rm, rid, &found) == RECORD_OK);

    assert(found.id == 100);
    assert(found.code == 200);

    printf("[PASS] SELECT\n");

    /* 主キー重複 */
    assert(record_insert(&rm, &record, &rid) == RECORD_DUPLICATE);

    printf("[PASS] DUPLICATE KEY\n");

    /* UPDATE */
    assert(record_update(&rm, 100, 300) == RECORD_OK);

    assert(record_find(&rm, 100, &rid) == RECORD_OK);
    assert(record_read(&rm, rid, &found) == RECORD_OK);
    assert(found.code == 300);

    printf("[PASS] UPDATE\n");

    /* 永続化・ファイルクローズ */
    assert(disk_sync(&disk) == 0);
    assert(disk_close(&disk) == 0);

    /* ファイルを再度開く */
    assert(disk_open(&disk, TEST_DB_PATH) == 0);

    record_manager_init(&rm, &disk);

    assert(record_find(&rm, 100, &rid) == RECORD_OK);
    assert(record_read(&rm, rid, &found) == RECORD_OK);
    assert(found.code == 300);

    printf("[PASS] PERSISTENCE\n");

    /* DELETE */
    assert(record_delete(&rm, 100) == RECORD_OK);
    assert(record_find(&rm, 100, &rid) == RECORD_NOT_FOUND);

    printf("[PASS] DELETE\n");

    /* 終了処理 */
    assert(disk_sync(&disk) == 0);
    assert(disk_close(&disk) == 0);

    printf("\nAll tests passed.\n");

    return 0;
}