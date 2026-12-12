#include <gtest/gtest.h>
#include <string>
#include <utility>
#include "DynamicArray.hpp"

TEST(DynamicArray, DefaultIsEmpty) {
    DynamicArray<int> a;
    EXPECT_EQ(a.GetSize(), 0u);
    EXPECT_TRUE(a.IsEmpty());
}

TEST(DynamicArray, SizeConstructorFillsWithDefaults) {
    DynamicArray<int> a(5);
    EXPECT_EQ(a.GetSize(), 5u);
    for(size_t i=0; i<5; ++i) { EXPECT_EQ(a[i], 0); }
}

TEST(DynamicArray, AddKeepsOrderAndGrows) {
    DynamicArray<int> a;
    for(int i=0; i<1000; ++i) { a.Add(i); }
    EXPECT_EQ(a.GetSize(), 1000u);
    for(int i=0; i<1000; ++i) { EXPECT_EQ(a[i], i); }
}

TEST(DynamicArray, AddElementOfItselfIsSafe) {
    DynamicArray<std::string> a;
    a.Add("x");
    for(int i=0; i<20; ++i) { a.Add(a[0]); }   // при росте массива ссылка на a[0] не должна «протухнуть»
    EXPECT_EQ(a.GetSize(), 21u);
    EXPECT_EQ(a[20], "x");
}

TEST(DynamicArray, IndexOutOfRangeThrows) {
    DynamicArray<int> a;
    a.Add(1);
    EXPECT_THROW(a[1], std::out_of_range);
    const DynamicArray<int>& c = a;
    EXPECT_THROW(c[100], std::out_of_range);
}

TEST(DynamicArray, CopyIsIndependent) {
    DynamicArray<int> a;
    a.Add(1); a.Add(2);
    DynamicArray<int> copy(a);
    a.Add(3);
    EXPECT_EQ(copy.GetSize(), 2u);
    EXPECT_EQ(copy[1], 2);
}

TEST(DynamicArray, CopyAssignmentAndSelfAssignment) {
    DynamicArray<int> a;
    a.Add(1); a.Add(2);
    DynamicArray<int> b;
    b.Add(100);
    b = a;
    a.Add(3);
    EXPECT_EQ(b.GetSize(), 2u);
    b = b;
    EXPECT_EQ(b.GetSize(), 2u);
    EXPECT_EQ(b[0], 1);
}

TEST(DynamicArray, MoveTransfersAndEmptiesSource) {
    DynamicArray<int> a;
    a.Add(1); a.Add(2);
    DynamicArray<int> moved(std::move(a));
    EXPECT_EQ(moved.GetSize(), 2u);
    EXPECT_EQ(a.GetSize(), 0u);

    DynamicArray<int> assigned;
    assigned = std::move(moved);
    EXPECT_EQ(assigned.GetSize(), 2u);
    EXPECT_EQ(moved.GetSize(), 0u);
}

TEST(DynamicArray, ResizeShrinkAndGrow) {
    DynamicArray<int> a;
    a.Add(1); a.Add(2); a.Add(3);
    a.Resize(1);
    EXPECT_EQ(a.GetSize(), 1u);
    EXPECT_EQ(a[0], 1);
    a.Resize(3);
    EXPECT_EQ(a[1], 0);
    EXPECT_EQ(a[2], 0);
    a.Resize(0);
    EXPECT_TRUE(a.IsEmpty());
}

TEST(DynamicArray, RemoveLast) {
    DynamicArray<int> a;
    EXPECT_THROW(a.RemoveLast(), std::out_of_range);
    a.Add(1); a.Add(2);
    a.RemoveLast();
    EXPECT_EQ(a.GetSize(), 1u);
    EXPECT_EQ(a[0], 1);
}
