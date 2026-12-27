#define UT_CUSTOM_MOCK_st_pixel_buffer_set_solid

void utm_st_pixel_buffer_set_solid(const struct st_pixel_buffer *pixels, size_t index,
   uint32_t color)
{
   pixels->primary[index] = pixels->alternate[index] = color;
}

static void copies_padded_rows_and_palette_atomically(void)
{
   uint32_t primary[4] = {0}, alternate[4] = {0};
   struct st_pixel_buffer raster = {primary, alternate, 2, 2, NULL};
   struct st_console_rect damage = {0};
   BYTE indices[] = {0, 1, 255, 1, 0};
   const tODBitmapColor palette[] = {{0x12, 0x34, 0x56}, {0xef, 0xcd, 0xab}};
   tODBitmapFrame frame = {indices, sizeof(indices), 3, palette};

   LocalBitmap.palette_size = 2;
   frame.stride = 1;
   UT_ASSERT_EQ_INT(IO_ERROR_INVALID_ARGUMENT, utt_ODBitmapCopyFrame(&frame, &raster, &damage));
   frame.stride = 3;
   frame.length = 1;
   UT_ASSERT_EQ_INT(IO_ERROR_INVALID_ARGUMENT, utt_ODBitmapCopyFrame(&frame, &raster, &damage));
   frame.length = 4;
   UT_ASSERT_EQ_INT(IO_ERROR_INVALID_ARGUMENT, utt_ODBitmapCopyFrame(&frame, &raster, &damage));
   frame.length = 5;
   frame.stride = 0xffffffffUL;
   UT_ASSERT_EQ_INT(IO_ERROR_INVALID_ARGUMENT, utt_ODBitmapCopyFrame(&frame, &raster, &damage));
   frame.stride = 3;
   indices[4] = 2;
   UT_ASSERT_EQ_INT(IO_ERROR_INVALID_ARGUMENT, utt_ODBitmapCopyFrame(&frame, &raster, &damage));
   UT_ASSERT_EQ_UINT(0, damage.width);
   UT_ASSERT_EQ_UINT(0, primary[0]);

   indices[4] = 0;
   UT_ASSERT_EQ_INT(0, utt_ODBitmapCopyFrame(&frame, &raster, &damage));
   UT_ASSERT_EQ_UINT(2, damage.width);
   UT_ASSERT_EQ_UINT(2, damage.height);
   UT_ASSERT_EQ_UINT(0x80123456UL, primary[0]);
   UT_ASSERT_EQ_UINT(0x80efcdabUL, primary[1]);
   UT_ASSERT_EQ_UINT(primary[1], primary[2]);
   UT_ASSERT_EQ_UINT(primary[0], primary[3]);
   UT_ASSERT_EQ_UINT(primary[3], alternate[3]);
}

static const UTTestCase ut_cases[] = {
   {"frame and palette", copies_padded_rows_and_palette_atomically}
};
