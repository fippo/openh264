#include <gtest/gtest.h>
#include "utils.h"
#include "memory_align.h"
#include "cpu.h"
#include "cpu_core.h"
#include "macros.h"

#define CALC_PSNR_TEST_NUM 20

using namespace WelsCommon;

static void FillRandom (uint8_t* pBuff, const int32_t iSize) {
  for (int32_t n = 0; n < iSize; n++) {
    pBuff[n] = rand() % 256;
  }
}

#if defined(X86_ASM)
#if defined(HAVE_AVX2)
static int64_t WelsCalcSqeAnchor_c (const uint8_t* pTar, const int32_t iTarStride,
                                    const uint8_t* pRef, const int32_t iRefStride,
                                    const int32_t iWidth, const int32_t iHeight) {
  int64_t iSqe = 0;
  for (int32_t y = 0; y < iHeight; y++) {
    for (int32_t x = 0; x < iWidth; x++) {
      const int32_t kiT = pTar[y * iTarStride + x] - pRef[y * iRefStride + x];
      iSqe += kiT * kiT;
    }
  }
  return iSqe;
}

TEST (CalcPsnr, WelsCalcSqe_avx2) {
  int32_t iCpuCores = 1;
  if (! (WelsCPUFeatureDetect (&iCpuCores) & WELS_CPU_AVX2)) {
    return;
  }
  for (int32_t iTestIdx = 0; iTestIdx < CALC_PSNR_TEST_NUM; iTestIdx++) {
    // the routine only handles whole 32 pixel chunks
    const int32_t kiWidth = 32 + (rand() % 60) * 32;
    const int32_t kiHeight = 1 + rand() % 68;
    const int32_t kiTarStride = kiWidth + (rand() % 4) * 16;
    const int32_t kiRefStride = kiWidth + (rand() % 4) * 16;
    uint8_t* pTar = static_cast<uint8_t*> (WelsMallocz (kiTarStride * kiHeight, "pTar"));
    ASSERT_TRUE (pTar != NULL);
    uint8_t* pRef = static_cast<uint8_t*> (WelsMallocz (kiRefStride * kiHeight, "pRef"));
    ASSERT_TRUE (pRef != NULL);

    FillRandom (pTar, kiTarStride * kiHeight);
    FillRandom (pRef, kiRefStride * kiHeight);

    EXPECT_EQ (WelsCalcSqeAnchor_c (pTar, kiTarStride, pRef, kiRefStride, kiWidth, kiHeight),
               WelsCalcSqe_avx2 (pTar, kiTarStride, pRef, kiRefStride, kiWidth, kiHeight));

    WELS_SAFE_FREE (pTar, "pTar");
    WELS_SAFE_FREE (pRef, "pRef");
  }
}

TEST (CalcPsnr, WelsCalcSqe_avx2_Empty) {
  int32_t iCpuCores = 1;
  if (! (WelsCPUFeatureDetect (&iCpuCores) & WELS_CPU_AVX2)) {
    return;
  }
  uint8_t uiTar[32] = {0};
  uint8_t uiRef[32] = {0};
  EXPECT_EQ (int64_t (0), WelsCalcSqe_avx2 (uiTar, 32, uiRef, 32, 0, 4));
  EXPECT_EQ (int64_t (0), WelsCalcSqe_avx2 (uiTar, 32, uiRef, 32, 32, 0));
}
#endif//HAVE_AVX2
#endif//X86_ASM

TEST (CalcPsnr, CompareAgainstC) {
  int32_t iCpuCores = 1;
  const uint32_t kuiCpuFlag = WelsCPUFeatureDetect (&iCpuCores);
  for (int32_t iTestIdx = 0; iTestIdx < CALC_PSNR_TEST_NUM; iTestIdx++) {
    // widths that are not a multiple of 32 exercise the right edge
    const int32_t kiWidth = 1 + rand() % 600;
    const int32_t kiHeight = 1 + rand() % 68;
    const int32_t kiTarStride = kiWidth + rand() % 32;
    const int32_t kiRefStride = kiWidth + rand() % 32;
    uint8_t* pTar = static_cast<uint8_t*> (WelsMallocz (kiTarStride * kiHeight, "pTar"));
    ASSERT_TRUE (pTar != NULL);
    uint8_t* pRef = static_cast<uint8_t*> (WelsMallocz (kiRefStride * kiHeight, "pRef"));
    ASSERT_TRUE (pRef != NULL);

    FillRandom (pTar, kiTarStride * kiHeight);
    FillRandom (pRef, kiRefStride * kiHeight);

    EXPECT_EQ (WelsCalcPsnr (pTar, kiTarStride, pRef, kiRefStride, kiWidth, kiHeight, 0),
               WelsCalcPsnr (pTar, kiTarStride, pRef, kiRefStride, kiWidth, kiHeight, kuiCpuFlag));

    WELS_SAFE_FREE (pTar, "pTar");
    WELS_SAFE_FREE (pRef, "pRef");
  }
}

TEST (CalcPsnr, IdenticalPictures) {
  int32_t iCpuCores = 1;
  const uint32_t kuiCpuFlag = WelsCPUFeatureDetect (&iCpuCores);
  const int32_t kiWidth = 176;
  const int32_t kiHeight = 144;
  uint8_t* pTar = static_cast<uint8_t*> (WelsMallocz (kiWidth * kiHeight, "pTar"));
  ASSERT_TRUE (pTar != NULL);

  FillRandom (pTar, kiWidth * kiHeight);

  EXPECT_EQ (99.99f, WelsCalcPsnr (pTar, kiWidth, pTar, kiWidth, kiWidth, kiHeight, kuiCpuFlag));

  WELS_SAFE_FREE (pTar, "pTar");
}

TEST (CalcPsnr, NullPictures) {
  int32_t iCpuCores = 1;
  const uint32_t kuiCpuFlag = WelsCPUFeatureDetect (&iCpuCores);
  uint8_t uiTar[16] = {0};
  EXPECT_EQ (-1.0f, WelsCalcPsnr (NULL, 16, uiTar, 16, 16, 1, kuiCpuFlag));
  EXPECT_EQ (-1.0f, WelsCalcPsnr (uiTar, 16, NULL, 16, 16, 1, kuiCpuFlag));
}

// 2048 * 2048 * 255^2 does not fit in 32 bit, so this only adds up if the
// accumulator is widened along the way
TEST (CalcPsnr, WorstCaseDoesNotWrap) {
  int32_t iCpuCores = 1;
  const uint32_t kuiCpuFlag = WelsCPUFeatureDetect (&iCpuCores);
  const int32_t kiWidth = 2048;
  const int32_t kiHeight = 2048;
  uint8_t* pTar = static_cast<uint8_t*> (WelsMallocz (kiWidth * kiHeight, "pTar"));
  ASSERT_TRUE (pTar != NULL);
  uint8_t* pRef = static_cast<uint8_t*> (WelsMallocz (kiWidth * kiHeight, "pRef"));
  ASSERT_TRUE (pRef != NULL);

  memset (pTar, 0, kiWidth * kiHeight);
  memset (pRef, 255, kiWidth * kiHeight);

  // every sample is off by the maximum, which is a PSNR of 0
  EXPECT_EQ (0.0f, WelsCalcPsnr (pTar, kiWidth, pRef, kiWidth, kiWidth, kiHeight, kuiCpuFlag));
  EXPECT_EQ (WelsCalcPsnr (pTar, kiWidth, pRef, kiWidth, kiWidth, kiHeight, 0),
             WelsCalcPsnr (pTar, kiWidth, pRef, kiWidth, kiWidth, kiHeight, kuiCpuFlag));

  WELS_SAFE_FREE (pTar, "pTar");
  WELS_SAFE_FREE (pRef, "pRef");
}
