#pragma once
#include <QMainWindow>
#include <random>
#include "TextIndex.hpp"
#include "Benchmark.hpp"
#include "TreeDictionary.hpp"

class QPlainTextEdit;
class QTextBrowser;
class QTableWidget;
class QLineEdit;
class QSpinBox;
class QDoubleSpinBox;
class QComboBox;
class QCheckBox;
class QLabel;
class QStackedWidget;
class QScrollArea;
class TreeView;
class HashView;
class ChartWidget;

// Все обработчики подключены лямбдами, поэтому макрос Q_OBJECT не нужен.
class MainWindow : public QMainWindow {
public:
    explicit MainWindow(QWidget* parent = nullptr);

private:
    // сборка интерфейса
    QWidget* BuildInputPanel();
    QWidget* BuildIndexTab();
    QWidget* BuildPagesTab();
    QWidget* BuildStructureTab();
    QWidget* BuildLabTab();
    QWidget* BuildCompareTab();
    void ApplyStyle();

    // действия
    IndexOptions ReadOptions() const;
    void WriteOptions(const IndexOptions& options);
    void OnBuild();
    void OnOpenText();
    void OnSaveIndex();
    void OnLoadIndex();
    void OnExportIndexCsv();
    void OnVerify();
    void OnSearchChanged();
    void OnRunBenchmark();
    void OnExportBenchmarkCsv();

    // обновление представлений
    void RefreshTable();
    void RefreshPages();
    void RefreshStructure();
    void RefreshChart();
    void RefreshLab();
    void LabAdd(const std::string& key);

    TextIndex index;
    DynamicArray<BenchmarkRow> benchRows;
    BstDictionary<std::string, int> labBst;
    AvlDictionary<std::string, int> labAvl;
    unsigned labCounter = 0;
    std::mt19937 labRandom{12345};

    // ввод и настройки
    QPlainTextEdit* textInput;
    QSpinBox* spinPage;
    QCheckBox* checkNormalize;
    QComboBox* comboStructure;
    QComboBox* comboHash;
    QComboBox* comboProbe;
    QSpinBox* spinCapacity;
    QDoubleSpinBox* spinP;
    QDoubleSpinBox* spinQ;
    QCheckBox* checkAutoRebuild;
    QLabel* labelBuildInfo;

    // вкладка «Указатель»
    QLineEdit* editSearch;
    QLabel* labelSearchResult;
    QTableWidget* tableIndex;

    // вкладка «Страницы»
    QTextBrowser* browserPages;

    // вкладка «Структура»
    QLabel* labelStructure;
    QSpinBox* spinDepth;
    QStackedWidget* stackStructure;
    TreeView* viewTree;
    HashView* viewHash;

    // вкладка «Лаборатория деревьев»
    QLineEdit* editLabKey;
    QLabel* labelLabBst;
    QLabel* labelLabAvl;
    TreeView* viewLabBst;
    TreeView* viewLabAvl;

    // вкладка «Сравнение»
    QSpinBox* spinMaxN;
    QSpinBox* spinPoints;
    QSpinBox* spinRepeats;
    QCheckBox* checkStructure[4];
    QCheckBox* checkOrder[3];
    QComboBox* comboMetric;
    QComboBox* comboChartOrder;
    QCheckBox* checkLog;
    QTableWidget* tableBench;
    ChartWidget* chart;
};
