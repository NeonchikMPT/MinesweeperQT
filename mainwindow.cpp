#include "mainwindow.h"

#include <QAction>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>
#include <QSet>

#include <utility>

// Цвет цифры в зависимости от числа мин вокруг (индекс = число)
static const QString kNumberColors[] = {
    "black",   // 0 (пустая)
    "#0000ff", // 1
    "#008000", // 2
    "#ff0000", // 3
    "#000080", // 4
    "#800000", // 5
    "#008080", // 6
    "#000000", // 7
    "#808080"  // 8
};

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("Сапёр");

    auto *central = new QWidget(this);
    setCentralWidget(central);

    auto *outerLayout = new QVBoxLayout(central);
    outerLayout->setContentsMargins(8, 8, 8, 8);

    // Верхняя панель: мины | Новая игра | время
    auto *topBar = new QHBoxLayout;

    const QString hudStyle =
        "background:#111; color:#ff4040; font-size:20px;"
        "font-weight:bold; padding:2px 8px; border-radius:4px;";

    m_minesLabel = new QLabel(central);
    m_minesLabel->setAlignment(Qt::AlignCenter);
    m_minesLabel->setStyleSheet(hudStyle);
    m_minesLabel->setMinimumWidth(70);

    auto *newGameButton = new QPushButton("Новая игра", central);
    connect(newGameButton, &QPushButton::clicked, this, [this] {
        newGame(m_rows, m_cols, m_mines);
    });

    m_timeLabel = new QLabel(central);
    m_timeLabel->setAlignment(Qt::AlignCenter);
    m_timeLabel->setStyleSheet(hudStyle);
    m_timeLabel->setMinimumWidth(70);

    topBar->addWidget(m_minesLabel);
    topBar->addStretch();
    topBar->addWidget(newGameButton);
    topBar->addStretch();
    topBar->addWidget(m_timeLabel);

    outerLayout->addLayout(topBar);

    // Поле в отдельном виджете
    auto *fieldWidget = new QWidget(central);
    outerLayout->addWidget(fieldWidget);

    m_grid = new QGridLayout(fieldWidget);
    m_grid->setSpacing(0);
    m_grid->setContentsMargins(0, 0, 0, 0);

    outerLayout->setSizeConstraint(QLayout::SetFixedSize);

    // Таймер (стартует с первого клика)
    m_timer = new QTimer(this);
    m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout, this, [this] {
        ++m_elapsed;
        updateHud();
    });

    // Меню
    auto *gameMenu = menuBar()->addMenu("Игра");
    auto *newGameAction = gameMenu->addAction("Новая игра");
    connect(newGameAction, &QAction::triggered, this, [this] {
        newGame(m_rows, m_cols, m_mines);
    });

    auto *difficultyMenu = menuBar()->addMenu("Сложность");

    auto *beginnerAction = difficultyMenu->addAction("Новичок (9×9, 10 мин)");
    auto *amateurAction  = difficultyMenu->addAction("Любитель (16×16, 40 мин)");
    auto *expertAction   = difficultyMenu->addAction("Профи (30×16, 99 мин)");
    auto *customAction   = difficultyMenu->addAction("Свой размер...");

    connect(beginnerAction, &QAction::triggered, this, [this] { newGame(9, 9, 10); });
    connect(amateurAction,  &QAction::triggered, this, [this] { newGame(16, 16, 40); });
    connect(expertAction,   &QAction::triggered, this, [this] { newGame(16, 30, 99); });
    connect(customAction,   &QAction::triggered, this, [this] { showCustomGameDialog(); });

    // Стартовая игра
    newGame(9, 9, 10);
}

void MainWindow::buildField(int rows, int cols)
{
    qDeleteAll(m_buttons);   // удаляем старые кнопки (поле пересоздаётся)
    m_buttons.clear();

    m_rows = rows;
    m_cols = cols;

    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            auto *btn = new QPushButton;
            btn->setFixedSize(32, 32);
            m_grid->addWidget(btn, r, c);
            m_buttons.append(btn);

            // левый клик — открыть клетку
            connect(btn, &QPushButton::clicked, this, [this, r, c] {
                openCell(r, c);
            });

            // правый клик — флажок
            btn->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(btn, &QPushButton::customContextMenuRequested, this, [this, r, c] {
                toggleFlag(r, c);
            });

            // для двойного клика (аккорда) — метка с индексом и фильтр событий
            btn->setProperty("cellIndex", index(r, c));
            btn->installEventFilter(this);
        }
    }
}

void MainWindow::newGame(int rows, int cols, int mines)
{
    m_mines = mines;
    m_gameOver = false;
    m_minesPlaced = false;
    m_openedCount = 0;
    m_flagCount = 0;
    m_elapsed = 0;

    m_timer->stop();

    buildField(rows, cols);
    m_cells = QVector<Cell>(rows * cols);

    updateHud();
}

void MainWindow::placeMines(int safeR, int safeC)
{
    // безопасная зона: кликнутая клетка + её соседи 3×3
    QSet<int> safe;
    for (int dr = -1; dr <= 1; ++dr) {
        for (int dc = -1; dc <= 1; ++dc) {
            const int r = safeR + dr;
            const int c = safeC + dc;
            if (inField(r, c))
                safe.insert(index(r, c));
        }
    }

    // список всех клеток, кроме безопасных
    QVector<int> positions;
    positions.reserve(m_cells.size());

    for (int i = 0; i < m_cells.size(); ++i) {
        if (safe.contains(i))
            continue;
        positions.append(i);
    }

    // если поле совсем маленькое и мин не уместить — исключаем только саму клетку
    if (positions.size() < m_mines) {
        positions.clear();
        for (int i = 0; i < m_cells.size(); ++i) {
            if (i == index(safeR, safeC))
                continue;
            positions.append(i);
        }
    }

    // перемешиваем (Фишер–Йетс)
    for (int i = positions.size() - 1; i > 0; --i) {
        int j = QRandomGenerator::global()->bounded(i + 1);
        std::swap(positions[i], positions[j]);
    }

    // первые m_mines индексов — мины
    for (int k = 0; k < m_mines && k < positions.size(); ++k)
        m_cells[positions[k]].mine = true;

    // считаем цифры вокруг (без изменений)
    for (int r = 0; r < m_rows; ++r) {
        for (int c = 0; c < m_cols; ++c) {
            if (m_cells[index(r, c)].mine)
                continue;

            int count = 0;
            for (int dr = -1; dr <= 1; ++dr) {
                for (int dc = -1; dc <= 1; ++dc) {
                    if (dr == 0 && dc == 0)
                        continue;
                    if (inField(r + dr, c + dc) && m_cells[index(r + dr, c + dc)].mine)
                        ++count;
                }
            }
            m_cells[index(r, c)].around = count;
        }
    }
}

void MainWindow::openCell(int r, int c)
{
    if (m_gameOver || !inField(r, c))
        return;

    // таймер стартует с первого хода
    if (!m_timer->isActive())
        m_timer->start();

    Cell &cell = m_cells[index(r, c)];
    if (cell.opened || cell.flagged)
        return;

    // мины ставятся на первый клик — он всегда безопасен
    if (!m_minesPlaced) {
        placeMines(r, c);
        m_minesPlaced = true;
    }

    cell.opened = true;
    QPushButton *btn = m_buttons[index(r, c)];

    // поражение
    if (cell.mine) {
        m_gameOver = true;
        m_timer->stop();
        btn->setText("*");
        btn->setStyleSheet("background: #e05050; border: 1px solid #a0a0a0; font-weight: bold;");
        revealAllMines();
        QMessageBox::information(this, "Поражение", "Вы попали на мину!");
        return;
    }

    ++m_openedCount;

    btn->setStyleSheet(QString("background: #d8d8d8; border: 1px solid #a0a0a0;"
                               "font-weight: bold; color: %1;")
                           .arg(kNumberColors[cell.around]));

    if (cell.around > 0) {
        btn->setText(QString::number(cell.around));
        checkWin();
        return;
    }

    // пустая клетка — рекурсивно раскрываем соседей
    for (int dr = -1; dr <= 1; ++dr) {
        for (int dc = -1; dc <= 1; ++dc) {
            if (dr == 0 && dc == 0)
                continue;
            openCell(r + dr, c + dc);
        }
    }

    checkWin();
}

void MainWindow::toggleFlag(int r, int c)
{
    if (m_gameOver)
        return;

    Cell &cell = m_cells[index(r, c)];
    if (cell.opened)
        return;

    cell.flagged = !cell.flagged;
    if (cell.flagged)
        ++m_flagCount;
    else
        --m_flagCount;

    updateHud();
    m_buttons[index(r, c)]->setText(cell.flagged ? "🚩" : "");
}

void MainWindow::chordOpen(int r, int c)
{
    if (m_gameOver || !inField(r, c))
        return;

    Cell &cell = m_cells[index(r, c)];
    if (!cell.opened || cell.around == 0)
        return;   // аккорд работает только по открытой цифре

    // считаем флажки вокруг
    int flaggedAround = 0;
    for (int dr = -1; dr <= 1; ++dr) {
        for (int dc = -1; dc <= 1; ++dc) {
            if (dr == 0 && dc == 0)
                continue;
            if (inField(r + dr, c + dc) && m_cells[index(r + dr, c + dc)].flagged)
                ++flaggedAround;
        }
    }

    // флагов ровно столько, сколько показывает цифра → остальное безопасно
    if (flaggedAround != cell.around)
        return;

    for (int dr = -1; dr <= 1; ++dr) {
        for (int dc = -1; dc <= 1; ++dc) {
            if (dr == 0 && dc == 0)
                continue;
            openCell(r + dr, c + dc);   // flagged/opened клетки пропустит сам
        }
    }
}

bool MainWindow::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonDblClick) {
        if (auto *btn = qobject_cast<QPushButton*>(obj)) {
            const int idx = btn->property("cellIndex").toInt();
            chordOpen(idx / m_cols, idx % m_cols);
            return true;
        }
    }
    return QMainWindow::eventFilter(obj, event);
}

void MainWindow::revealAllMines()
{
    for (int i = 0; i < m_cells.size(); ++i) {
        if (!m_cells[i].mine)
            continue;

        QPushButton *btn = m_buttons[i];
        btn->setText("*");
        btn->setStyleSheet("background: #e05050; border: 1px solid #a0a0a0; font-weight: bold;");
    }
}

void MainWindow::checkWin()
{
    if (m_gameOver)
        return;

    if (m_openedCount == m_rows * m_cols - m_mines) {
        m_gameOver = true;
        m_timer->stop();
        QMessageBox::information(this, "Победа!", "Вы выиграли!");
    }
}

void MainWindow::updateHud()
{
    const int remaining = m_mines - m_flagCount;
    m_minesLabel->setText(QString("%1").arg(remaining, 3, 10, QChar('0')));
    m_timeLabel->setText(QString("%1").arg(m_elapsed, 3, 10, QChar('0')));
}

void MainWindow::showCustomGameDialog()
{
    QDialog dialog(this);
    dialog.setWindowTitle("Свой размер");

    auto *rowsSpin = new QSpinBox(&dialog);
    rowsSpin->setRange(8, 24);
    rowsSpin->setValue(m_rows);

    auto *colsSpin = new QSpinBox(&dialog);
    colsSpin->setRange(8, 30);
    colsSpin->setValue(m_cols);

    auto *minesSpin = new QSpinBox(&dialog);
    minesSpin->setRange(1, 300);
    minesSpin->setValue(m_mines);

    auto *form = new QFormLayout();
    form->addRow("Строк:", rowsSpin);
    form->addRow("Столбцов:", colsSpin);
    form->addRow("Мин:", minesSpin);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    auto *layout = new QVBoxLayout(&dialog);
    layout->addLayout(form);
    layout->addWidget(buttons);

    if (dialog.exec() == QDialog::Accepted) {
        int rows = rowsSpin->value();
        int cols = colsSpin->value();
        int mines = minesSpin->value();

        if (mines >= rows * cols)
            mines = rows * cols - 1;

        newGame(rows, cols, mines);
    }
}
