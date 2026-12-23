#include "unity.h"
#include "boot_flash.h"
#include "boot_config.h"
#include "boot_protocol.h"
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

void test_slot_helpers(void)
{
    TEST_ASSERT_EQUAL_UINT32(SLOT_A_ADDR, boot_slot_base(SLOT_A));
    TEST_ASSERT_EQUAL_UINT32(SLOT_B_ADDR, boot_slot_base(SLOT_B));
    TEST_ASSERT_EQUAL_UINT32(SLOT_A_SIZE, boot_slot_size(SLOT_A));
    TEST_ASSERT_EQUAL_UINT32(SLOT_B_SIZE, boot_slot_size(SLOT_B));
    TEST_ASSERT_EQUAL_UINT8(1, boot_slot_is_valid(SLOT_A));
    TEST_ASSERT_EQUAL_UINT8(1, boot_slot_is_valid(SLOT_B));
    TEST_ASSERT_EQUAL_UINT8(0, boot_slot_is_valid(SLOT_NONE));
}

void test_crc32_known_vector(void)
{
    const uint8_t data[] = "123456789";
    uint32_t crc = 0xFFFFFFFFUL;
    crc = boot_crc32_update(crc, data, 9);
    crc = boot_crc32_final(crc);
    TEST_ASSERT_EQUAL_HEX32(0xCBF43926UL, crc);
}

void test_crc32_empty(void)
{
    uint32_t crc = 0xFFFFFFFFUL;
    crc = boot_crc32_final(crc);
    TEST_ASSERT_EQUAL_HEX32(0x00000000UL, crc);
}

void test_flash_layout_constants(void)
{
    TEST_ASSERT_EQUAL_UINT32(0x08000000UL, BOOTLOADER_ADDR);
    TEST_ASSERT_EQUAL_UINT32(0x10000UL,    BOOTLOADER_SIZE);
    TEST_ASSERT_EQUAL_UINT32(0x08010000UL, SLOT_A_ADDR);
    TEST_ASSERT_EQUAL_UINT32(0x30000UL,    SLOT_A_SIZE);
    TEST_ASSERT_EQUAL_UINT32(0x08040000UL, SLOT_B_ADDR);
    TEST_ASSERT_EQUAL_UINT32(0x38000UL,    SLOT_B_SIZE);
    TEST_ASSERT_EQUAL_UINT32(0x08078000UL, META_ADDR);
    TEST_ASSERT_EQUAL_UINT32(0x8000UL,     META_SIZE);

    TEST_ASSERT_TRUE(BOOTLOADER_ADDR + BOOTLOADER_SIZE <= SLOT_A_ADDR);
    TEST_ASSERT_TRUE(SLOT_A_ADDR + SLOT_A_SIZE <= SLOT_B_ADDR);
    TEST_ASSERT_TRUE(SLOT_B_ADDR + SLOT_B_SIZE <= META_ADDR);
    TEST_ASSERT_TRUE(META_ADDR + META_SIZE <= FLASH_BASE_ADDR + FLASH_TOTAL_SIZE);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_slot_helpers);
    RUN_TEST(test_crc32_known_vector);
    RUN_TEST(test_crc32_empty);
    RUN_TEST(test_flash_layout_constants);
    return UNITY_END();
}