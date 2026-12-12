#include "MainWindow.h"
#include "VisualWidgets.h"
#include "IndexStorage.hpp"
#include "SampleText.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressDialog>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <chrono>

namespace {

QString U(const char* text) { return QString::fromUtf8(text); }
QString S(const std::string& text) { return QString::fromStdString(text); }

QColor ColorOf(Structure s) {
    switch(s) {
        case Structure::Bst: return Palette::Bst();
        case Structure::Avl: return Palette::Avl();
        case Structure::HashChain: return Palette::HashChain();
        default: return Palette::HashOpen();
    }
}

QString CsvField(const QString& value) {
    QString escaped = value;
    escaped.replace("\"", "\"\"");
    return "\"" + escaped + "\"";
}

QString DistinctPages(const PositionList& positions) {
    QStringList pages;
    size_t last = 0;
    for(size_t i=0; i<positions.GetSize(); ++i) {
        if(positions[i].page!=last) {
            pages << QString::number(positions[i].page);
            last = positions[i].page;
        }
    }
    return pages.join(", ");
}

QScrollArea* Scroll(QWidget* inner) {
    QScrollArea* area = new QScrollArea;
    area->setWidgetResizable(true);
    area->setFrameShape(QFrame::NoFrame);
    area->setWidget(inner);
    return area;
}

}  // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(U("Алфавитный указатель — сравнение алгоритмов поиска"));
    resize(1360, 860);

    QSplitter* splitter = new QSplitter(Qt::Horizontal);
    splitter->addWidget(BuildInputPanel());

    QTabWidget* tabs = new QTabWidget;
    tabs->addTab(BuildIndexTab(), U("Указатель"));
    tabs->addTab(BuildPagesTab(), U("Страницы"));
    tabs->addTab(BuildStructureTab(), U("Структура"));
    tabs->addTab(BuildLabTab(), U("Лаборатория деревьев"));
    tabs->addTab(BuildCompareTab(), U("Сравнение алгоритмов"));
    splitter->addWidget(tabs);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({ 390, 970 });
    setCentralWidget(splitter);

    ApplyStyle();
    textInput->setPlainText(S(SampleText()));
    OnBuild();
    RefreshLab();
    statusBar()->showMessage(U("Готово. Измените параметры слева и нажмите «Построить указатель»."));
}

void MainWindow::ApplyStyle() {
    setStyleSheet(U(R"(
        QWidget { font-size: 10pt; color: #1F2937; }
        QMainWindow, QSplitter { background: #F3F4F6; }
        QTabWidget::pane { border: 1px solid #D1D5DB; border-radius: 8px; background: white; top: -1px; }
        QTabBar::tab { padding: 8px 16px; margin-right: 2px; background: #E5E7EB;
                       border-top-left-radius: 8px; border-top-right-radius: 8px; }
        QTabBar::tab:selected { background: white; color: #1D4ED8; font-weight: 600; }
        QGroupBox { border: 1px solid #D1D5DB; border-radius: 8px; margin-top: 12px; padding-top: 10px; background: white; }
        QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: #374151; font-weight: 600; }
        QPushButton { background: #FFFFFF; border: 1px solid #CBD5E1; border-radius: 6px; padding: 6px 12px; }
        QPushButton:hover { background: #EEF2FF; }
        QPushButton:pressed { background: #E0E7FF; }
        QPushButton#primary { background: #2563EB; color: white; border: none; font-weight: 600; padding: 9px 14px; }
        QPushButton#primary:hover { background: #1D4ED8; }
        QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QPlainTextEdit, QTextBrowser {
            border: 1px solid #CBD5E1; border-radius: 6px; padding: 4px 6px; background: white; }
        QTableWidget { border: none; gridline-color: #E5E7EB; alternate-background-color: #F9FAFB; }
        QHeaderView::section { background: #F3F4F6; border: none; border-bottom: 1px solid #D1D5DB;
                               padding: 6px; font-weight: 600; }
        QLabel#hint { color: #6B7280; }
        QLabel#result { background: #EFF6FF; border: 1px solid #BFDBFE; border-radius: 6px; padding: 6px 10px; }
    )"));
}

// ------------------------------------------------------------------ панель ввода

QWidget* MainWindow::BuildInputPanel() {
    QWidget* panel = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(panel);

    layout->addWidget(new QLabel(U("<b>Исходный текст</b>")));
    textInput = new QPlainTextEdit;
    textInput->setPlaceholderText(U("Введите или вставьте текст. Перевод строки тоже разделяет слова."));
    layout->addWidget(textInput, 1);

    QHBoxLayout* fileRow = new QHBoxLayout;
    QPushButton* btnOpen = new QPushButton(U("Открыть файл…"));
    QPushButton* btnSample = new QPushButton(U("Пример"));
    QPushButton* btnRandom = new QPushButton(U("Случайный текст…"));
    fileRow->addWidget(btnOpen);
    fileRow->addWidget(btnSample);
    fileRow->addWidget(btnRandom);
    layout->addLayout(fileRow);

    QGroupBox* group = new QGroupBox(U("Параметры указателя"));
    QFormLayout* form = new QFormLayout(group);
    spinPage = new QSpinBox;
    spinPage->setRange(1, 100000);
    spinPage->setValue(300);
    spinPage->setSuffix(U(" симв."));
    checkNormalize = new QCheckBox(U("Без учёта регистра и знаков препинания"));
    checkNormalize->setChecked(true);
    comboStructure = new QComboBox;
    for(Structure s : { Structure::Bst, Structure::Avl, Structure::HashChain, Structure::HashOpen }) {
        comboStructure->addItem(S(StructureTitle(s)));
    }
    comboStructure->setCurrentIndex(1);
    form->addRow(U("Размер страницы:"), spinPage);
    form->addRow(U("Словарь:"), comboStructure);
    form->addRow(checkNormalize);
    layout->addWidget(group);

    QGroupBox* hashGroup = new QGroupBox(U("Хеш-таблица"));
    QFormLayout* hashForm = new QFormLayout(hashGroup);
    comboHash = new QComboBox;
    for(HashKind h : { HashKind::Polynomial, HashKind::Fnv1a, HashKind::CharSum }) { comboHash->addItem(S(HashTitle(h))); }
    comboProbe = new QComboBox;
    comboProbe->addItem(U("Линейное"));
    comboProbe->addItem(U("Квадратичное"));
    spinCapacity = new QSpinBox;
    spinCapacity->setRange(1, 1000000);
    spinCapacity->setValue(16);
    spinP = new QDoubleSpinBox;
    spinP->setRange(1.1, 100.0);
    spinP->setDecimals(1);
    spinP->setValue(4.0);
    spinP->setToolTip(U("Сжать таблицу в q раз, когда элементов стало не больше вместимости / p"));
    spinQ = new QDoubleSpinBox;
    spinQ->setRange(1.1, 10.0);
    spinQ->setDecimals(1);
    spinQ->setValue(2.0);
    spinQ->setToolTip(U("Во сколько раз расширять и сжимать таблицу. Должно быть p ≥ q > 1"));
    checkAutoRebuild = new QCheckBox(U("Автоматическая перестройка"));
    checkAutoRebuild->setChecked(true);
    hashForm->addRow(U("Хеш-функция:"), comboHash);
    hashForm->addRow(U("Адресация:"), comboProbe);
    hashForm->addRow(U("Начальная вместимость:"), spinCapacity);
    hashForm->addRow(U("p (порог сжатия):"), spinP);
    hashForm->addRow(U("q (коэффициент):"), spinQ);
    hashForm->addRow(checkAutoRebuild);
    layout->addWidget(hashGroup);

    QPushButton* btnBuild = new QPushButton(U("Построить указатель"));
    btnBuild->setObjectName("primary");
    layout->addWidget(btnBuild);

    labelBuildInfo = new QLabel;
    labelBuildInfo->setObjectName("hint");
    labelBuildInfo->setWordWrap(true);
    layout->addWidget(labelBuildInfo);

    QHBoxLayout* saveRow = new QHBoxLayout;
    QPushButton* btnSave = new QPushButton(U("Сохранить в файл…"));
    QPushButton* btnLoad = new QPushButton(U("Загрузить из файла…"));
    saveRow->addWidget(btnSave);
    saveRow->addWidget(btnLoad);
    layout->addLayout(saveRow);

    connect(btnBuild, &QPushButton::clicked, this, [this]() { OnBuild(); });
    connect(btnOpen, &QPushButton::clicked, this, [this]() { OnOpenText(); });
    connect(btnSample, &QPushButton::clicked, this, [this]() { textInput->setPlainText(S(SampleText())); OnBuild(); });
    connect(btnRandom, &QPushButton::clicked, this, [this]() {
        bool ok = false;
        int words = QInputDialog::getInt(this, U("Случайный текст"), U("Сколько слов:"), 3000, 10, 200000, 100, &ok);
        if(!ok) { return; }
        textInput->setPlainText(S(GenerateText(static_cast<size_t>(words), 2024)));
        OnBuild();
    });
    connect(btnSave, &QPushButton::clicked, this, [this]() { OnSaveIndex(); });
    connect(btnLoad, &QPushButton::clicked, this, [this]() { OnLoadIndex(); });

    panel->setMinimumWidth(360);
    return panel;
}

IndexOptions MainWindow::ReadOptions() const {
    IndexOptions o;
    o.pageSize = static_cast<size_t>(spinPage->value());
    o.normalize = checkNormalize->isChecked();
    o.dict.structure = static_cast<Structure>(comboStructure->currentIndex());
    o.dict.hash = static_cast<HashKind>(comboHash->currentIndex());
    o.dict.probe = static_cast<ProbeKind>(comboProbe->currentIndex());
    o.dict.hashConfig.initialCapacity = static_cast<size_t>(spinCapacity->value());
    o.dict.hashConfig.p = spinP->value();
    o.dict.hashConfig.q = spinQ->value();
    o.dict.hashConfig.autoRebuild = checkAutoRebuild->isChecked();
    return o;
}

void MainWindow::WriteOptions(const IndexOptions& o) {
    spinPage->setValue(static_cast<int>(o.pageSize));
    checkNormalize->setChecked(o.normalize);
    comboStructure->setCurrentIndex(static_cast<int>(o.dict.structure));
    comboHash->setCurrentIndex(static_cast<int>(o.dict.hash));
    comboProbe->setCurrentIndex(static_cast<int>(o.dict.probe));
    spinCapacity->setValue(static_cast<int>(o.dict.hashConfig.initialCapacity));
    spinP->setValue(o.dict.hashConfig.p);
    spinQ->setValue(o.dict.hashConfig.q);
    checkAutoRebuild->setChecked(o.dict.hashConfig.autoRebuild);
}

// ------------------------------------------------------------------ вкладки

QWidget* MainWindow::BuildIndexTab() {
    QWidget* tab = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(tab);

    QHBoxLayout* top = new QHBoxLayout;
    editSearch = new QLineEdit;
    editSearch->setPlaceholderText(U("Найти слово или начало слова…"));
    editSearch->setClearButtonEnabled(true);
    QPushButton* btnVerify = new QPushButton(U("Проверить корректность"));
    QPushButton* btnCsv = new QPushButton(U("Экспорт указателя в CSV…"));
    top->addWidget(editSearch, 1);
    top->addWidget(btnVerify);
    top->addWidget(btnCsv);
    layout->addLayout(top);

    labelSearchResult = new QLabel;
    labelSearchResult->setObjectName("result");
    labelSearchResult->setWordWrap(true);
    layout->addWidget(labelSearchResult);

    tableIndex = new QTableWidget;
    tableIndex->setColumnCount(4);
    tableIndex->setHorizontalHeaderLabels({ U("Слово"), U("Страницы"), U("Строки (страница:строка)"), U("Раз") });
    tableIndex->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tableIndex->setAlternatingRowColors(true);
    tableIndex->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableIndex->verticalHeader()->setVisible(false);
    tableIndex->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tableIndex->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    tableIndex->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tableIndex->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    layout->addWidget(tableIndex, 1);

    connect(editSearch, &QLineEdit::textChanged, this, [this]() { OnSearchChanged(); });
    connect(btnVerify, &QPushButton::clicked, this, [this]() { OnVerify(); });
    connect(btnCsv, &QPushButton::clicked, this, [this]() { OnExportIndexCsv(); });
    return tab;
}

QWidget* MainWindow::BuildPagesTab() {
    QWidget* tab = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(tab);
    QLabel* hint = new QLabel(U("Так текст разбит на страницы. Найденное слово подсвечивается. "
                                "Первая страница заполняется не больше чем наполовину, каждая десятая — не больше чем на 3/4."));
    hint->setObjectName("hint");
    hint->setWordWrap(true);
    layout->addWidget(hint);
    browserPages = new QTextBrowser;
    layout->addWidget(browserPages, 1);
    return tab;
}

QWidget* MainWindow::BuildStructureTab() {
    QWidget* tab = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(tab);

    QHBoxLayout* top = new QHBoxLayout;
    labelStructure = new QLabel;
    labelStructure->setObjectName("result");
    labelStructure->setWordWrap(true);
    spinDepth = new QSpinBox;
    spinDepth->setRange(1, 14);
    spinDepth->setValue(5);
    spinDepth->setPrefix(U("Глубина дерева: "));
    top->addWidget(labelStructure, 1);
    top->addWidget(spinDepth);
    layout->addLayout(top);

    stackStructure = new QStackedWidget;
    viewTree = new TreeView;
    viewHash = new HashView;
    stackStructure->addWidget(Scroll(viewTree));
    stackStructure->addWidget(Scroll(viewHash));
    layout->addWidget(stackStructure, 1);

    connect(spinDepth, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int) { RefreshStructure(); });
    return tab;
}

QWidget* MainWindow::BuildLabTab() {
    QWidget* tab = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(tab);

    QLabel* hint = new QLabel(U("Одни и те же ключи вставляются в обычное и АВЛ-дерево. Добавьте 15 ключей по возрастанию: "
                                "обычное дерево превратится в цепочку, а АВЛ поворотами сохранит баланс."));
    hint->setObjectName("hint");
    hint->setWordWrap(true);
    layout->addWidget(hint);

    QHBoxLayout* row = new QHBoxLayout;
    editLabKey = new QLineEdit;
    editLabKey->setPlaceholderText(U("Ключ (слово)"));
    QPushButton* btnAdd = new QPushButton(U("Добавить"));
    QPushButton* btnRemove = new QPushButton(U("Удалить"));
    QPushButton* btnSorted = new QPushButton(U("+15 по возрастанию"));
    QPushButton* btnRandom = new QPushButton(U("+15 случайных"));
    QPushButton* btnClear = new QPushButton(U("Очистить"));
    row->addWidget(editLabKey, 1);
    for(QPushButton* b : { btnAdd, btnRemove, btnSorted, btnRandom, btnClear }) { row->addWidget(b); }
    layout->addLayout(row);

    QSplitter* split = new QSplitter(Qt::Horizontal);
    for(int side=0; side<2; ++side) {
        QWidget* box = new QWidget;
        QVBoxLayout* boxLayout = new QVBoxLayout(box);
        boxLayout->setContentsMargins(0, 0, 0, 0);
        QLabel* label = new QLabel;
        label->setObjectName("result");
        TreeView* view = new TreeView;
        boxLayout->addWidget(label);
        boxLayout->addWidget(Scroll(view), 1);
        split->addWidget(box);
        if(side==0) { labelLabBst = label; viewLabBst = view; }
        else { labelLabAvl = label; viewLabAvl = view; }
    }
    layout->addWidget(split, 1);

    connect(btnAdd, &QPushButton::clicked, this, [this]() {
        std::string key = editLabKey->text().trimmed().toStdString();
        if(!key.empty()) { LabAdd(key); }
        editLabKey->clear();
        RefreshLab();
    });
    connect(editLabKey, &QLineEdit::returnPressed, btnAdd, &QPushButton::click);
    connect(btnRemove, &QPushButton::clicked, this, [this]() {
        std::string key = editLabKey->text().trimmed().toStdString();
        try {
            labBst.Remove(key);
            labAvl.Remove(key);
            editLabKey->clear();
        }
        catch(const std::out_of_range&) {
            statusBar()->showMessage(U("Такого ключа нет в деревьях"), 4000);
        }
        RefreshLab();
    });
    connect(btnSorted, &QPushButton::clicked, this, [this]() {
        for(int i=0; i<15; ++i) { LabAdd(QString("k%1").arg(labCounter++, 3, 10, QChar('0')).toStdString()); }
        RefreshLab();
    });
    connect(btnRandom, &QPushButton::clicked, this, [this]() {
        for(int i=0; i<15; ++i) {
            std::string key;
            for(int k=0; k<3; ++k) { key.push_back(static_cast<char>('a' + labRandom()%26)); }
            LabAdd(key);
        }
        RefreshLab();
    });
    connect(btnClear, &QPushButton::clicked, this, [this]() {
        labBst.Clear();
        labAvl.Clear();
        labCounter = 0;
        RefreshLab();
    });
    return tab;
}

QWidget* MainWindow::BuildCompareTab() {
    QWidget* tab = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(tab);

    QGroupBox* group = new QGroupBox(U("Параметры замеров"));
    QGridLayout* grid = new QGridLayout(group);
    spinMaxN = new QSpinBox;
    spinMaxN->setRange(100, 100000);
    spinMaxN->setSingleStep(1000);
    spinMaxN->setValue(20000);
    spinMaxN->setPrefix(U("n до "));
    spinPoints = new QSpinBox;
    spinPoints->setRange(2, 12);
    spinPoints->setValue(5);
    spinPoints->setSuffix(U(" точек"));
    spinRepeats = new QSpinBox;
    spinRepeats->setRange(1, 10);
    spinRepeats->setValue(3);
    spinRepeats->setSuffix(U(" повтора"));
    grid->addWidget(spinMaxN, 0, 0);
    grid->addWidget(spinPoints, 0, 1);
    grid->addWidget(spinRepeats, 0, 2);

    int column = 0;
    Structure all[4] = { Structure::Bst, Structure::Avl, Structure::HashChain, Structure::HashOpen };
    for(int i=0; i<4; ++i) {
        checkStructure[i] = new QCheckBox(S(StructureTitle(all[i])));
        checkStructure[i]->setChecked(true);
        grid->addWidget(checkStructure[i], 1, column++);
    }
    column = 0;
    InputOrder orders[3] = { InputOrder::Sorted, InputOrder::Reverse, InputOrder::Random };
    for(int i=0; i<3; ++i) {
        checkOrder[i] = new QCheckBox(S(OrderTitle(orders[i])));
        checkOrder[i]->setChecked(true);
        grid->addWidget(checkOrder[i], 2, column++);
    }
    QPushButton* btnRun = new QPushButton(U("Запустить замеры"));
    btnRun->setObjectName("primary");
    QPushButton* btnCsv = new QPushButton(U("Экспорт в CSV…"));
    QPushButton* btnPng = new QPushButton(U("Сохранить график…"));
    grid->addWidget(btnRun, 2, 3);
    grid->addWidget(btnCsv, 3, 2);
    grid->addWidget(btnPng, 3, 3);
    QLabel* hint = new QLabel(U("Хеш-таблица и АВЛ берутся с настроек слева. Обычное дерево на отсортированных данных "
                                "работает долго — так и должно быть, это видно на графике."));
    hint->setObjectName("hint");
    hint->setWordWrap(true);
    grid->addWidget(hint, 3, 0, 1, 2);
    layout->addWidget(group);

    QHBoxLayout* chartRow = new QHBoxLayout;
    comboMetric = new QComboBox;
    comboMetric->addItems({ U("Время построения, мс"), U("Время поиска, мкс"), U("Высота дерева"),
                            U("Коллизии"), U("Повороты / перестройки") });
    comboChartOrder = new QComboBox;
    for(InputOrder o : orders) { comboChartOrder->addItem(S(OrderTitle(o))); }
    comboChartOrder->setCurrentIndex(0);
    checkLog = new QCheckBox(U("Логарифмическая шкала"));
    chartRow->addWidget(new QLabel(U("График:")));
    chartRow->addWidget(comboMetric, 1);
    chartRow->addWidget(new QLabel(U("Порядок:")));
    chartRow->addWidget(comboChartOrder);
    chartRow->addWidget(checkLog);
    layout->addLayout(chartRow);

    QSplitter* split = new QSplitter(Qt::Vertical);
    chart = new ChartWidget;
    split->addWidget(chart);
    tableBench = new QTableWidget;
    tableBench->setColumnCount(9);
    tableBench->setHorizontalHeaderLabels({ U("Структура"), U("Порядок"), U("n"), U("Построение, мс"), U("Поиск, мкс"),
                                            U("Высота"), U("Коллизии"), U("Повороты/перестройки"), U("Макс. цепочка") });
    tableBench->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tableBench->setAlternatingRowColors(true);
    tableBench->verticalHeader()->setVisible(false);
    tableBench->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    split->addWidget(tableBench);
    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 2);
    layout->addWidget(split, 1);

    connect(btnRun, &QPushButton::clicked, this, [this]() { OnRunBenchmark(); });
    connect(btnCsv, &QPushButton::clicked, this, [this]() { OnExportBenchmarkCsv(); });
    connect(btnPng, &QPushButton::clicked, this, [this]() {
        QString path = QFileDialog::getSaveFileName(this, U("Сохранить график"), "chart.png", "PNG (*.png)");
        if(!path.isEmpty() && !chart->grab().save(path)) {
            QMessageBox::warning(this, U("Ошибка"), U("Не удалось сохранить изображение"));
        }
    });
    connect(comboMetric, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { RefreshChart(); });
    connect(comboChartOrder, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { RefreshChart(); });
    connect(checkLog, &QCheckBox::toggled, this, [this](bool) { RefreshChart(); });
    return tab;
}

// ------------------------------------------------------------------ действия

void MainWindow::OnBuild() {
    if(spinP->value()<spinQ->value()) {
        QMessageBox::warning(this, U("Некорректные параметры"), U("Для перестройки хеш-таблицы должно быть p ≥ q > 1."));
        return;
    }
    IndexOptions options = ReadOptions();
    std::string text = textInput->toPlainText().toStdString();

    QApplication::setOverrideCursor(Qt::WaitCursor);
    try { index.Build(text, options); }
    catch(const std::exception& e) {
        QApplication::restoreOverrideCursor();
        QMessageBox::warning(this, U("Не удалось построить указатель"), S(e.what()));
        return;
    }
    QApplication::restoreOverrideCursor();

    labelBuildInfo->setText(U("Разных слов: %1\nСтраниц: %2\nУказатель построен за %3 мкс (%4)")
                                .arg(index.GetCount()).arg(index.GetPageCount())
                                .arg(index.GetBuildMicros(), 0, 'f', 1).arg(S(StructureTitle(options.dict.structure))));
    RefreshTable();
    RefreshPages();
    RefreshStructure();
    statusBar()->showMessage(U("Указатель построен"), 4000);
}

void MainWindow::OnOpenText() {
    QString path = QFileDialog::getOpenFileName(this, U("Открыть текст"), QString(),
                                                U("Текстовые файлы (*.txt);;Все файлы (*)"));
    if(path.isEmpty()) { return; }
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, U("Ошибка"), U("Не удалось открыть файл"));
        return;
    }
    QByteArray data = file.readAll();
    if(data.startsWith("\xEF\xBB\xBF")) { data.remove(0, 3); }
    textInput->setPlainText(QString::fromUtf8(data));
    OnBuild();
}

void MainWindow::OnSaveIndex() {
    if(!index.IsBuilt()) { return; }
    QString path = QFileDialog::getSaveFileName(this, U("Сохранить указатель"), "index.json", "JSON (*.json)");
    if(path.isEmpty()) { return; }
    try {
        std::string json = IndexStorage::ToJson(index);
        QFile file(path);
        if(!file.open(QIODevice::WriteOnly) || file.write(json.data(), static_cast<qint64>(json.size()))<0) {
            throw std::runtime_error("Не удалось записать файл");
        }
        statusBar()->showMessage(U("Сохранено: ") + path, 4000);
    }
    catch(const std::exception& e) { QMessageBox::warning(this, U("Ошибка"), S(e.what())); }
}

void MainWindow::OnLoadIndex() {
    QString path = QFileDialog::getOpenFileName(this, U("Загрузить указатель"), QString(), "JSON (*.json)");
    if(path.isEmpty()) { return; }
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, U("Ошибка"), U("Не удалось открыть файл"));
        return;
    }
    QByteArray data = file.readAll();
    try { IndexStorage::FromJson(std::string(data.constData(), static_cast<size_t>(data.size())), index); }
    catch(const std::exception& e) {
        QMessageBox::warning(this, U("Файл не загружен"), S(e.what()));
        return;
    }
    WriteOptions(index.GetOptions());
    textInput->setPlainText(S(index.GetText()));
    labelBuildInfo->setText(U("Загружено из файла. Разных слов: %1, страниц: %2").arg(index.GetCount()).arg(index.GetPageCount()));
    RefreshTable();
    RefreshPages();
    RefreshStructure();
    statusBar()->showMessage(U("Указатель загружен и проверен"), 4000);
}

void MainWindow::OnExportIndexCsv() {
    if(!index.IsBuilt()) { return; }
    QString path = QFileDialog::getSaveFileName(this, U("Экспорт указателя"), "index.csv", "CSV (*.csv)");
    if(path.isEmpty()) { return; }
    QByteArray out("\xEF\xBB\xBF");   // BOM, чтобы Excel правильно прочитал кириллицу
    out += "word,pages,count\n";
    DynamicArray<IndexEntry> entries = index.GetSortedEntries();
    for(size_t i=0; i<entries.GetSize(); ++i) {
        QString line = CsvField(S(entries[i].word)) + "," + CsvField(DistinctPages(entries[i].positions).replace(",", "")) +
                       "," + QString::number(entries[i].positions.GetSize()) + "\n";
        out += line.toUtf8();
    }
    QFile file(path);
    if(!file.open(QIODevice::WriteOnly) || file.write(out)<0) {
        QMessageBox::warning(this, U("Ошибка"), U("Не удалось записать файл"));
        return;
    }
    statusBar()->showMessage(U("Сохранено: ") + path, 4000);
}

void MainWindow::OnVerify() {
    QApplication::setOverrideCursor(Qt::WaitCursor);
    std::string report;
    bool ok = index.Verify(report);
    QApplication::restoreOverrideCursor();
    if(ok) { QMessageBox::information(this, U("Проверка пройдена"), S(report)); }
    else { QMessageBox::warning(this, U("Проверка не пройдена"), S(report)); }
}

void MainWindow::OnSearchChanged() {
    RefreshTable();
    RefreshPages();

    std::string word = editSearch->text().trimmed().toStdString();
    if(word.empty() || !index.IsBuilt()) {
        labelSearchResult->setText(U("Введите слово — покажу страницы и время поиска в выбранной структуре."));
        return;
    }
    // одиночный поиск слишком быстрый для часов, поэтому усредняем по многим повторам
    const int repeats = 200;
    const PositionList* found = nullptr;
    auto start = std::chrono::steady_clock::now();
    for(int i=0; i<repeats; ++i) { found = index.Lookup(word); }
    double micros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / repeats;

    QString structure = S(StructureTitle(index.GetOptions().dict.structure));
    if(found!=nullptr) {
        labelSearchResult->setText(U("«%1»: страницы %2 (всего вхождений: %3). Поиск за %4 мкс, %5")
                                       .arg(S(word)).arg(DistinctPages(*found)).arg(found->GetSize())
                                       .arg(micros, 0, 'f', 3).arg(structure));
    }
    else {
        labelSearchResult->setText(U("Слова «%1» нет. Слов с таким началом: %2. Поиск за %3 мкс, %4")
                                       .arg(S(word)).arg(tableIndex->rowCount()).arg(micros, 0, 'f', 3).arg(structure));
    }
}

void MainWindow::OnRunBenchmark() {
    BenchmarkConfig config;
    Structure all[4] = { Structure::Bst, Structure::Avl, Structure::HashChain, Structure::HashOpen };
    InputOrder orders[3] = { InputOrder::Sorted, InputOrder::Reverse, InputOrder::Random };
    for(int i=0; i<4; ++i) { if(checkStructure[i]->isChecked()) { config.structures.Add(all[i]); } }
    for(int i=0; i<3; ++i) { if(checkOrder[i]->isChecked()) { config.orders.Add(orders[i]); } }
    if(config.structures.IsEmpty() || config.orders.IsEmpty()) {
        QMessageBox::information(this, U("Замеры"), U("Выберите хотя бы одну структуру и один порядок данных."));
        return;
    }
    if(spinP->value()<spinQ->value()) {
        QMessageBox::warning(this, U("Некорректные параметры"), U("Для перестройки хеш-таблицы должно быть p ≥ q > 1."));
        return;
    }
    size_t maxN = static_cast<size_t>(spinMaxN->value());
    size_t points = static_cast<size_t>(spinPoints->value());
    for(size_t k=1; k<=points; ++k) { config.sizes.Add(std::max<size_t>(10, maxN*k/points)); }
    config.repeats = static_cast<size_t>(spinRepeats->value());
    config.dict = ReadOptions().dict;

    QProgressDialog progress(U("Идут замеры…"), U("Отмена"), 0, 1, this);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(0);
    progress.setValue(0);
    try {
        benchRows = RunBenchmark(config, [&](size_t done, size_t total) {
            progress.setMaximum(static_cast<int>(total));
            progress.setValue(static_cast<int>(done));
            QApplication::processEvents();
            return !progress.wasCanceled();
        });
    }
    catch(const std::exception& e) {
        QMessageBox::warning(this, U("Ошибка замеров"), S(e.what()));
        return;
    }

    tableBench->setRowCount(static_cast<int>(benchRows.GetSize()));
    for(size_t i=0; i<benchRows.GetSize(); ++i) {
        const BenchmarkRow& r = benchRows[i];
        QStringList cells = { S(StructureTitle(r.structure)), S(OrderTitle(r.order)), QString::number(r.n),
                              QString::number(r.buildMs, 'f', 3), QString::number(r.searchUs, 'f', 3),
                              QString::number(r.height), QString::number(r.collisions),
                              QString::number(r.rebuilds), QString::number(r.maxChain) };
        for(int c=0; c<cells.size(); ++c) {
            QTableWidgetItem* item = new QTableWidgetItem(cells[c]);
            if(c>=2) { item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter); }
            tableBench->setItem(static_cast<int>(i), c, item);
        }
    }
    RefreshChart();
    statusBar()->showMessage(U("Замеры завершены: %1 измерений").arg(benchRows.GetSize()), 5000);
}

void MainWindow::OnExportBenchmarkCsv() {
    if(benchRows.IsEmpty()) {
        QMessageBox::information(this, U("Экспорт"), U("Сначала запустите замеры."));
        return;
    }
    QString path = QFileDialog::getSaveFileName(this, U("Экспорт замеров"), "benchmark.csv", "CSV (*.csv)");
    if(path.isEmpty()) { return; }
    std::string csv = ToCsv(benchRows);
    QFile file(path);
    if(!file.open(QIODevice::WriteOnly) || file.write(csv.data(), static_cast<qint64>(csv.size()))<0) {
        QMessageBox::warning(this, U("Ошибка"), U("Не удалось записать файл"));
        return;
    }
    statusBar()->showMessage(U("Сохранено: ") + path, 4000);
}

// ------------------------------------------------------------------ обновление представлений

void MainWindow::RefreshTable() {
    tableIndex->setRowCount(0);
    if(!index.IsBuilt()) { return; }
    std::string prefix = editSearch->text().trimmed().toStdString();
    DynamicArray<IndexEntry> entries = prefix.empty() ? index.GetSortedEntries() : index.FindByPrefix(prefix);

    tableIndex->setUpdatesEnabled(false);
    tableIndex->setRowCount(static_cast<int>(entries.GetSize()));
    for(size_t i=0; i<entries.GetSize(); ++i) {
        const PositionList& positions = entries[i].positions;
        QStringList lines;
        for(size_t k=0; k<positions.GetSize() && k<12; ++k) {
            lines << QString("%1:%2").arg(positions[k].page).arg(positions[k].line);
        }
        QString linesText = lines.join("  ");
        if(positions.GetSize()>12) { linesText += U("  …"); }

        QTableWidgetItem* count = new QTableWidgetItem(QString::number(positions.GetSize()));
        count->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        int row = static_cast<int>(i);
        tableIndex->setItem(row, 0, new QTableWidgetItem(S(entries[i].word)));
        tableIndex->setItem(row, 1, new QTableWidgetItem(DistinctPages(positions)));
        tableIndex->setItem(row, 2, new QTableWidgetItem(linesText));
        tableIndex->setItem(row, 3, count);
    }
    tableIndex->setUpdatesEnabled(true);
}

void MainWindow::RefreshPages() {
    if(!index.IsBuilt()) { browserPages->clear(); return; }
    std::string key = editSearch->text().trimmed().toStdString();
    key = index.GetOptions().normalize ? Utf8::Normalize(key) : key;

    const DynamicArray<Page>& pages = index.GetPagination().pages;
    const DynamicArray<Token>& tokens = index.GetTokens();
    QString html;
    for(size_t p=0; p<pages.GetSize(); ++p) {
        html += U("<p><b>Страница %1</b> <span style='color:#6B7280'>(%2 из %3 символов)</span><br>")
                    .arg(p+1).arg(pages[p].usedChars).arg(pages[p].capacity);
        for(size_t i=0; i<pages[p].tokenCount; ++i) {
            const Token& token = tokens[pages[p].firstToken + i];
            QString word = S(token.text).toHtmlEscaped();
            if(!key.empty() && token.key==key) { word = "<span style='background:#FDE68A'><b>" + word + "</b></span>"; }
            html += word + " ";
        }
        html += "</p>";
    }
    browserPages->setHtml(html);
}

void MainWindow::RefreshStructure() {
    if(!index.IsBuilt()) { return; }
    Structure structure = index.GetOptions().dict.structure;
    StructureStats stats = index.GetStats();
    QString info = U("<b>%1</b>: слов %2. ").arg(S(StructureTitle(structure))).arg(index.GetCount());

    if(IsTree(structure)) {
        info += U("Высота дерева %1, поворотов %2.").arg(stats.height).arg(stats.rebuilds);
        std::vector<VisualNode> nodes;
        int counter = 0;
        LayoutTree(index.GetTreeRoot(), 0, spinDepth->value()-1, -1, nodes, counter);
        QString note;
        if(nodes.size()<index.GetCount()) {
            note = U("Показано %1 из %2 узлов (глубина не больше %3). Увеличьте глубину, чтобы увидеть больше.")
                       .arg(nodes.size()).arg(index.GetCount()).arg(spinDepth->value());
        }
        viewTree->SetNodes(nodes, ColorOf(structure), note);
        stackStructure->setCurrentIndex(0);
        spinDepth->setEnabled(true);
    }
    else {
        info += U("Вместимость %1, коллизий %2, перестроек %3, самая длинная %4: %5.")
                    .arg(stats.capacity).arg(stats.collisions).arg(stats.rebuilds)
                    .arg(structure==Structure::HashChain ? U("цепочка") : U("проба")).arg(stats.maxChain);
        DynamicArray<size_t> profile = index.GetLoadProfile();
        viewHash->SetProfile(std::vector<size_t>(profile.begin(), profile.end()), structure==Structure::HashOpen);
        stackStructure->setCurrentIndex(1);
        spinDepth->setEnabled(false);
    }
    labelStructure->setText(info);
}

void MainWindow::RefreshChart() {
    int metric = comboMetric->currentIndex();
    InputOrder order = static_cast<InputOrder>(comboChartOrder->currentIndex());
    static const char* names[] = { "Время построения, мс", "Время поиска, мкс", "Высота дерева", "Коллизии", "Повороты / перестройки" };

    std::vector<ChartSeries> series;
    Structure all[4] = { Structure::Bst, Structure::Avl, Structure::HashChain, Structure::HashOpen };
    for(Structure s : all) {
        if(metric==2 && !IsTree(s)) { continue; }    // у хеш-таблиц нет высоты
        if(metric==3 && IsTree(s)) { continue; }     // у деревьев нет коллизий
        ChartSeries line;
        line.name = S(StructureTitle(s));
        line.color = ColorOf(s);
        for(size_t i=0; i<benchRows.GetSize(); ++i) {
            const BenchmarkRow& r = benchRows[i];
            if(r.structure!=s || r.order!=order) { continue; }
            double value = metric==0 ? r.buildMs : metric==1 ? r.searchUs : metric==2 ? static_cast<double>(r.height)
                         : metric==3 ? static_cast<double>(r.collisions) : static_cast<double>(r.rebuilds);
            line.points.push_back(QPointF(static_cast<double>(r.n), value));
        }
        if(!line.points.empty()) { series.push_back(line); }
    }
    chart->SetData(U(names[metric]) + U(" — ") + S(OrderTitle(order)), U("Число слов n"), U(names[metric]),
                   series, checkLog->isChecked());
}

void MainWindow::LabAdd(const std::string& key) {
    labBst.Add(key, 1);
    labAvl.Add(key, 1);
}

void MainWindow::RefreshLab() {
    std::vector<VisualNode> bstNodes, avlNodes;
    int counter = 0;
    LayoutTree(labBst.GetRoot(), 0, 13, -1, bstNodes, counter);
    counter = 0;
    LayoutTree(labAvl.GetRoot(), 0, 13, -1, avlNodes, counter);
    viewLabBst->SetNodes(bstNodes, Palette::Bst());
    viewLabAvl->SetNodes(avlNodes, Palette::Avl());
    labelLabBst->setText(U("Обычное дерево: узлов %1, высота %2").arg(labBst.GetCount()).arg(labBst.GetHeight()));
    labelLabAvl->setText(U("АВЛ-дерево: узлов %1, высота %2, поворотов %3")
                             .arg(labAvl.GetCount()).arg(labAvl.GetHeight()).arg(labAvl.GetStats().rebuilds));
}
