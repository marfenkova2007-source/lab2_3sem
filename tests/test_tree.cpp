#include <gtest/gtest.h>
#include <string>
#include "TreeDictionary.hpp"

TEST(Tree, RemoveLeafOneChildTwoChildrenRoot) {
    for(int mode=0; mode<2; ++mode) {
        BstDictionary<int, int> bst;
        AvlDictionary<int, int> avl;
        IDictionary<int, int>* d = mode==0 ? static_cast<IDictionary<int, int>*>(&bst) : static_cast<IDictionary<int, int>*>(&avl);
        int keys[] = { 50, 30, 70, 20, 40, 60, 80, 65 };
        for(int k : keys) { d->Add(k, k); }

        d->Remove(20);   // лист
        EXPECT_FALSE(d->ContainsKey(20));
        d->Remove(60);   // один потомок (65)
        EXPECT_FALSE(d->ContainsKey(60));
        EXPECT_TRUE(d->ContainsKey(65));
        d->Remove(70);   // два потомка
        EXPECT_FALSE(d->ContainsKey(70));
        EXPECT_TRUE(d->ContainsKey(65));
        EXPECT_TRUE(d->ContainsKey(80));
        d->Remove(50);   // корень
        EXPECT_FALSE(d->ContainsKey(50));
        EXPECT_EQ(d->GetCount(), 4u);
        for(int k : { 30, 40, 65, 80 }) { EXPECT_EQ(d->Get(k), k); }
    }
}

TEST(Tree, PlainTreeDegeneratesOnSortedInput) {
    BstDictionary<int, int> bst;
    for(int i=0; i<500; ++i) { bst.Add(i, i); }
    EXPECT_EQ(bst.GetHeight(), 500u);
}

TEST(Tree, PlainTreeSurvivesHugeDegenerateTree) {
    BstDictionary<int, int> bst;
    for(int i=0; i<200000; ++i) { bst.Add(i, i); }   // итеративные Add/Clear: стек не переполняется
    EXPECT_EQ(bst.GetCount(), 200000u);
}

TEST(Tree, AvlStaysBalancedOnSortedInput) {
    AvlDictionary<int, int> avl;
    for(int i=0; i<1000; ++i) { avl.Add(i, i); }
    EXPECT_LE(avl.GetHeight(), 11u);   // 1,44*log2(1000) ~ 14, на практике 10
    EXPECT_GE(avl.GetHeight(), 10u);
}

// Проверка инварианта АВЛ: разница высот <= 1 в каждом узле, высота в узле верная, порядок ключей верный.
static int CheckAvl(const TreeNode<int, int>* node, bool& ok, int low, int high) {
    if(node==nullptr) { return 0; }
    if(node->item.key<=low || node->item.key>=high) { ok = false; }
    int l = CheckAvl(node->left, ok, low, node->item.key);
    int r = CheckAvl(node->right, ok, node->item.key, high);
    if(l-r>1 || r-l>1) { ok = false; }
    if(node->height != 1 + (l>r ? l : r)) { ok = false; }
    return 1 + (l>r ? l : r);
}

TEST(Tree, AvlInvariantHoldsAfterInsertsAndRemovals) {
    AvlDictionary<int, int> avl;
    bool ok = true;
    for(int i=0; i<300; ++i) { avl.Add((i*37)%301, i); }
    CheckAvl(avl.GetRoot(), ok, -1, 1000);
    EXPECT_TRUE(ok);
    for(int i=0; i<300; i+=3) { avl.Remove((i*37)%301); }
    CheckAvl(avl.GetRoot(), ok, -1, 1000);
    EXPECT_TRUE(ok);
    for(int i=1000; i>600; --i) { avl.Add(i, i); }
    CheckAvl(avl.GetRoot(), ok, -1, 2000);
    EXPECT_TRUE(ok);
}

TEST(Tree, AvlRotationsAreCounted) {
    AvlDictionary<int, int> avl;
    avl.Add(1, 1); avl.Add(2, 2);
    EXPECT_EQ(avl.GetStats().rebuilds, 0u);
    avl.Add(3, 3);   // нужен левый поворот
    EXPECT_EQ(avl.GetStats().rebuilds, 1u);
    EXPECT_EQ(avl.GetRoot()->item.key, 2);
}

TEST(Tree, EmptyTreeHeightIsZero) {
    BstDictionary<int, int> bst;
    AvlDictionary<int, int> avl;
    EXPECT_EQ(bst.GetHeight(), 0u);
    EXPECT_EQ(avl.GetHeight(), 0u);
    EXPECT_EQ(bst.GetRoot(), nullptr);
}
