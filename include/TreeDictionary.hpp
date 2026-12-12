#pragma once
#include <algorithm>
#include <stdexcept>
#include "IDictionary.hpp"
#include "IStructureInfo.hpp"
#include "DynamicArray.hpp"

template <typename TKey, typename TElement>
struct TreeNode {
    Pair<TKey, TElement> item;
    TreeNode* left;
    TreeNode* right;
    int height;   // высота поддерева; поддерживается только в АВЛ-режиме

    TreeNode(const TKey& k, const TElement& v) : item(k, v), left(nullptr), right(nullptr), height(1) {}
};

// Бинарное дерево поиска.
//   Balanced = false — обычное дерево (на отсортированных данных вырождается в список);
//   Balanced = true  — АВЛ-дерево (разница высот поддеревьев не больше 1).
// Вставка и удаление обычного дерева — итеративные, чтобы вырожденное дерево не переполняло стек.
template <typename TKey, typename TElement, bool Balanced>
class TreeDictionary : public IDictionary<TKey, TElement>, public IStructureInfo {
public:
    using Node = TreeNode<TKey, TElement>;

private:
    Node* root;
    size_t count;
    size_t rotations;

    static int H(const Node* node) { return node==nullptr ? 0 : node->height; }
    static void UpdateHeight(Node* node) { node->height = 1 + std::max(H(node->left), H(node->right)); }

    Node* RotateRight(Node* y) {
        Node* x = y->left;
        y->left = x->right;
        x->right = y;
        UpdateHeight(y);
        UpdateHeight(x);
        ++rotations;
        return x;
    }
    Node* RotateLeft(Node* x) {
        Node* y = x->right;
        x->right = y->left;
        y->left = x;
        UpdateHeight(x);
        UpdateHeight(y);
        ++rotations;
        return y;
    }
    Node* Rebalance(Node* node) {
        UpdateHeight(node);
        int balance = H(node->left) - H(node->right);
        if(balance>1) {
            if(H(node->left->left) < H(node->left->right)) { node->left = RotateLeft(node->left); }
            return RotateRight(node);
        }
        if(balance<-1) {
            if(H(node->right->right) < H(node->right->left)) { node->right = RotateRight(node->right); }
            return RotateLeft(node);
        }
        return node;
    }

    Node* AvlAdd(Node* node, const TKey& key, const TElement& value, bool& added) {
        if(node==nullptr) { added = true; return new Node(key, value); }
        if(key < node->item.key) { node->left = AvlAdd(node->left, key, value, added); }
        else if(node->item.key < key) { node->right = AvlAdd(node->right, key, value, added); }
        else { node->item.value = value; return node; }
        return Rebalance(node);
    }

    // Отцепляет минимальный узел поддерева и возвращает новый корень этого поддерева.
    Node* DetachMin(Node* node, Node*& minNode) {
        if(node->left==nullptr) {
            minNode = node;
            return node->right;
        }
        node->left = DetachMin(node->left, minNode);
        return Rebalance(node);
    }

    Node* AvlRemove(Node* node, const TKey& key, bool& removed) {
        if(node==nullptr) { return nullptr; }
        if(key < node->item.key) { node->left = AvlRemove(node->left, key, removed); }
        else if(node->item.key < key) { node->right = AvlRemove(node->right, key, removed); }
        else {
            removed = true;
            if(node->left==nullptr) {
                Node* right = node->right;
                delete node;
                return right;
            }
            if(node->right==nullptr) {
                Node* left = node->left;
                delete node;
                return left;
            }
            Node* minNode = nullptr;
            Node* newRight = DetachMin(node->right, minNode);
            minNode->left = node->left;
            minNode->right = newRight;
            delete node;
            node = minNode;
        }
        return Rebalance(node);
    }

    void PlainAdd(const TKey& key, const TElement& value) {
        Node** link = &root;
        while(*link!=nullptr) {
            Node* current = *link;
            if(key < current->item.key) { link = &current->left; }
            else if(current->item.key < key) { link = &current->right; }
            else { current->item.value = value; return; }
        }
        *link = new Node(key, value);
        ++count;
    }

    bool PlainRemove(const TKey& key) {
        Node** link = &root;
        while(*link!=nullptr) {
            Node* current = *link;
            if(key < current->item.key) { link = &current->left; }
            else if(current->item.key < key) { link = &current->right; }
            else { break; }
        }
        Node* node = *link;
        if(node==nullptr) { return false; }

        if(node->left==nullptr) { *link = node->right; }
        else if(node->right==nullptr) { *link = node->left; }
        else {
            Node** minLink = &node->right;
            while((*minLink)->left!=nullptr) { minLink = &(*minLink)->left; }
            Node* successor = *minLink;
            *minLink = successor->right;
            successor->left = node->left;
            successor->right = node->right;
            *link = successor;
        }
        delete node;
        return true;
    }

    const Node* FindNode(const TKey& key) const {
        const Node* node = root;
        while(node!=nullptr) {
            if(key < node->item.key) { node = node->left; }
            else if(node->item.key < key) { node = node->right; }
            else { return node; }
        }
        return nullptr;
    }

    // Итератор: симметричный обход (ключи по возрастанию) с явным стеком.
    class Iterator : public IIterator<Pair<TKey, TElement>> {
    private:
        DynamicArray<Node*> stack;
        Node* current;

        void PushLeftSpine(Node* node) {
            while(node!=nullptr) {
                stack.Add(node);
                node = node->left;
            }
        }
    public:
        explicit Iterator(Node* root) : stack(), current(nullptr) { PushLeftSpine(root); }

        Pair<TKey, TElement>& GetCurrentItem() override {
            if(current==nullptr) { throw std::out_of_range("Iterator is out of range"); }
            return current->item;
        }
        bool HasNext() override { return !stack.IsEmpty(); }
        bool Next() override {
            if(stack.IsEmpty()) {
                current = nullptr;
                return false;
            }
            Node* node = stack[stack.GetSize()-1];
            stack.RemoveLast();
            PushLeftSpine(node->right);
            current = node;
            return true;
        }
    };

public:
    TreeDictionary() : root(nullptr), count(0), rotations(0) {}
    ~TreeDictionary() override { Clear(); }
    TreeDictionary(const TreeDictionary&) = delete;
    TreeDictionary& operator=(const TreeDictionary&) = delete;

    void Add(const TKey& key, const TElement& element) override {
        if(Balanced) {
            bool added = false;
            root = AvlAdd(root, key, element, added);
            if(added) { ++count; }
        }
        else { PlainAdd(key, element); }
    }

    void Remove(const TKey& key) override {
        bool removed = false;
        if(Balanced) { root = AvlRemove(root, key, removed); }
        else { removed = PlainRemove(key); }
        if(!removed) { throw std::out_of_range("Key is not found in the dictionary"); }
        --count;
    }

    bool ContainsKey(const TKey& key) const override { return FindNode(key)!=nullptr; }
    size_t GetCount() const override { return count; }

    TElement Get(const TKey& key) const override {
        const Node* node = FindNode(key);
        if(node==nullptr) { throw std::out_of_range("Key is not found in the dictionary"); }
        return node->item.value;
    }
    TElement* Find(const TKey& key) override {
        const Node* node = FindNode(key);
        return node==nullptr ? nullptr : const_cast<TElement*>(&node->item.value);
    }
    const TElement* Find(const TKey& key) const override {
        const Node* node = FindNode(key);
        return node==nullptr ? nullptr : &node->item.value;
    }

    void Clear() override {
        DynamicArray<Node*> stack;
        if(root!=nullptr) { stack.Add(root); }
        while(!stack.IsEmpty()) {
            Node* node = stack[stack.GetSize()-1];
            stack.RemoveLast();
            if(node->left!=nullptr) { stack.Add(node->left); }
            if(node->right!=nullptr) { stack.Add(node->right); }
            delete node;
        }
        root = nullptr;
        count = 0;
        rotations = 0;
    }

    IIterator<Pair<TKey, TElement>>* CreateIterator() override { return new Iterator(root); }

    const Node* GetRoot() const { return root; }

    // Высота дерева. У АВЛ хранится в узлах, у обычного дерева считается обходом по уровням.
    size_t GetHeight() const {
        if(root==nullptr) { return 0; }
        if(Balanced) { return static_cast<size_t>(root->height); }
        DynamicArray<const Node*> queue;
        queue.Add(root);
        size_t head = 0;
        size_t height = 0;
        while(head<queue.GetSize()) {
            size_t levelEnd = queue.GetSize();
            while(head<levelEnd) {
                const Node* node = queue[head++];
                if(node->left!=nullptr) { queue.Add(node->left); }
                if(node->right!=nullptr) { queue.Add(node->right); }
            }
            ++height;
        }
        return height;
    }

    StructureStats GetStats() const override {
        StructureStats stats;
        stats.height = GetHeight();
        stats.rebuilds = rotations;
        stats.capacity = count;
        return stats;
    }
};

template <typename TKey, typename TElement>
using BstDictionary = TreeDictionary<TKey, TElement, false>;
template <typename TKey, typename TElement>
using AvlDictionary = TreeDictionary<TKey, TElement, true>;
