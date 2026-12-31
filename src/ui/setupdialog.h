#pragma once

#include <QDialog>

#include "core/board.h"
#include "core/engineregistry.h"

class QComboBox;
class QCheckBox;
class QLabel;
class QRadioButton;
class QSpinBox;

namespace gomoku {

struct GameSetup {
    RuleSet rule = RuleSet::Renju;
    Stone humanStone = Stone::Black;
    QString engineExe;
    int timeoutMs = 15000;
    bool showCoordinates = true;
    bool forbiddenLoses = false;
};

class SetupDialog : public QDialog {
    Q_OBJECT

public:
    explicit SetupDialog(QWidget *parent = nullptr);

    void setSetup(const GameSetup &setup);
    GameSetup setup() const;

private slots:
    void reloadEngines();
    void updateRuleHint();

private:
    void persist();

    QRadioButton *freeRule_ = nullptr;
    QRadioButton *renjuRule_ = nullptr;
    QRadioButton *playBlack_ = nullptr;
    QRadioButton *playWhite_ = nullptr;
    QComboBox *engineBox_ = nullptr;
    QLabel *engineHint_ = nullptr;
    QSpinBox *timeoutBox_ = nullptr;
    QCheckBox *coordsBox_ = nullptr;
    QCheckBox *forbiddenLosesBox_ = nullptr;

    QVector<EngineEntry> engines_;
};

} // namespace gomoku
