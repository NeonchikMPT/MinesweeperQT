#pragma once

#include <QMainWindow>
#include <QVector>

class QGridLayout;
class QPushButton;
class QLabel;
class QTimer;
class QEvent;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

protected:
    // следим за событиями кнопок (двойной клик = аккорд)
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    // одна клетка поля
    struct Cell {
        bool mine = false;      // стоит ли на клетке мина
        bool opened = false;    // открыта ли клетка
        bool flagged = false;   // стоит ли флажок
        int around = 0;         // сколько мин в соседних клетках
    };

    void buildField(int rows, int cols);          // пересоздаёт сетку кнопок
    void newGame(int rows, int cols, int mines);  // сбрасывает состояние и начинает новую игру
    void placeMines(int safeR, int safeC);        // ставит мины (первый клик всегда безопасен)
    void openCell(int r, int c);                  // открывает клетку (рекурсивно для пустых)
    void toggleFlag(int r, int c);                // ставит/снимает флажок
    void chordOpen(int r, int c);                 // аккорд: двойной клик по цифре
    void revealAllMines();                        // показывает все мины (при поражении)
    void checkWin();                              // проверяет победу
    void showCustomGameDialog();                  // диалог "Свой размер"
    void updateHud();                             // обновляет табло (мины / секунды)

    int index(int r, int c) const { return r * m_cols + c; }
    bool inField(int r, int c) const
    {
        return r >= 0 && r < m_rows && c >= 0 && c < m_cols;
    }

    int m_rows = 0;
    int m_cols = 0;
    int m_mines = 0;

    QGridLayout *m_grid = nullptr;
    QVector<QPushButton*> m_buttons;
    QVector<Cell> m_cells;

    bool m_gameOver = false;      // игра окончена (победой или поражением)
    bool m_minesPlaced = false;   // расставлены ли мины (они ставятся на первый клик)
    int m_openedCount = 0;        // сколько безопасных клеток открыто
    int m_flagCount = 0;          // сколько флажков расставлено
    int m_elapsed = 0;            // сколько секунд прошло с первого клика

    QLabel *m_minesLabel = nullptr;  // табло "осталось мин"
    QLabel *m_timeLabel = nullptr;   // табло "прошло секунд"
    QTimer *m_timer = nullptr;       // таймер игры
};
