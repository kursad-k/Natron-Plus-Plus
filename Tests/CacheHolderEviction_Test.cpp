/*
 * This file is part of Natron <https://natrongithub.github.io/>.
 * Natron is free software: you can redistribute it and/or modify it under
 * the terms of the GNU General Public License version 2 or later.
 */
#include <Python.h>

#include <algorithm>
#include <list>
#include <memory>
#include <string>

#include <gtest/gtest.h>
#include <QElapsedTimer>
#include <QThread>

#include "Engine/Cache.h"
#include "Engine/CacheEntryHolder.h"
#include "Engine/Image.h"
#include "Engine/ImageKey.h"
#include "Engine/ViewIdx.h"

NATRON_NAMESPACE_USING

namespace {
class TestHolder : public CacheEntryHolder
{
public:
    explicit TestHolder(const char* id) : _id(id) {}
    virtual std::string getCacheID() const OVERRIDE { return _id; }
private:
    std::string _id;
};

ImagePtr makeImage(Cache<Image>& cache, const TestHolder& holder, U64 version, unsigned int level, double width)
{
    ImageKey key(&holder, version, false, 0., ViewIdx(0), 1., false, false);
    const double extent = width * (1 << level);
    ImageParamsPtr params = Image::makeParams(RectD(0., 0., extent, extent), 1., level, false,
                                              ImagePlaneDesc::getRGBAComponents(), eImageBitDepthByte,
                                              eImagePremultiplicationPremultiplied, eImageFieldingOrderNone, eStorageModeRAM);
    ImagePtr image;
    cache.getOrCreate(key, params, NULL, &image);
    if (image) {
        image->allocateMemory();
    }
    return image;
}

bool contains(Cache<Image>& cache, const ImagePtr& image)
{
    std::list<ImagePtr> entries;
    cache.getCopy(&entries);
    return std::find(entries.begin(), entries.end(), image) != entries.end();
}

std::size_t ramUsed(Cache<Image>& cache, const TestHolder& holder)
{
    std::size_t ram = 0, disk = 0;
    cache.getMemoryStatsForCacheEntryHolder(&holder, &ram, &disk);
    EXPECT_EQ((std::size_t)0, disk);
    return ram;
}
}

TEST(CacheHolderEvictionTest, PreservesOtherHoldersAndFiltersTreeVersion)
{
    Cache<Image> cache("TestHolderEviction", NATRON_CACHE_VERSION, 1024ULL * 1024ULL * 1024ULL, 1.);
    TestHolder a("holder-a"), b("holder-b");
    const U64 keepVersion = 0x6666666666666666ULL;
    const U64 oldVersion = 0x7777777777777777ULL;
    ImagePtr aFirst = makeImage(cache, a, keepVersion, 0, 16.);
    ImagePtr bSecond = makeImage(cache, b, keepVersion, 1, 32.);
    ImagePtr bFirst = makeImage(cache, b, oldVersion, 0, 64.);
    ImagePtr aSecond = makeImage(cache, a, oldVersion, 1, 128.);
    ASSERT_TRUE(aFirst && bSecond && bFirst && aSecond);
    ASSERT_EQ(aFirst->getHashKey(), bSecond->getHashKey());
    ASSERT_EQ(bFirst->getHashKey(), aSecond->getHashKey());
    ASSERT_NE(aFirst, bSecond);
    ASSERT_NE(bFirst, aSecond);
    ASSERT_GT(aFirst->size(), (std::size_t)0);
    EXPECT_EQ(aFirst->size() + aSecond->size(), ramUsed(cache, a));
    EXPECT_EQ(bFirst->size() + bSecond->size(), ramUsed(cache, b));

    cache.removeAllEntriesWithDifferentNodeHashForHolderPublic(&a, keepVersion);
    QElapsedTimer timer;
    timer.start();
    while (contains(cache, aSecond) && timer.elapsed() < 5000) {
        QThread::msleep(1);
    }
    EXPECT_FALSE(contains(cache, aSecond));
    EXPECT_TRUE(contains(cache, aFirst));
    EXPECT_TRUE(contains(cache, bFirst));
    EXPECT_TRUE(contains(cache, bSecond));
    EXPECT_EQ(aFirst->size(), ramUsed(cache, a));
    EXPECT_EQ(bFirst->size() + bSecond->size(), ramUsed(cache, b));

    cache.removeAllEntriesForHolderPublic(&a, true);
    EXPECT_FALSE(contains(cache, aFirst));
    EXPECT_FALSE(contains(cache, aSecond));
    EXPECT_TRUE(contains(cache, bFirst));
    EXPECT_TRUE(contains(cache, bSecond));
    EXPECT_EQ((std::size_t)0, ramUsed(cache, a));
    EXPECT_EQ(bFirst->size() + bSecond->size(), ramUsed(cache, b));
    cache.waitForDeleterThread();
}
