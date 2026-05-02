#pragma once
#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QKeyEvent>

class PopupRemplissage : public QDialog {
    Q_OBJECT
public:
    // Les valeurs affichées
    QSpinBox* spinSpacing;
    QDoubleSpinBox* spinScale;
    QDoubleSpinBox* spinRotation;
    
    // Les nouveaux boutons +/-
    QPushButton* btnSpacingMinus;
    QPushButton* btnSpacingPlus;
    QPushButton* btnScaleMinus;
    QPushButton* btnScalePlus;
    QPushButton* btnRotationMinus;
    QPushButton* btnRotationPlus;

    // Le nouveau bouton Seed
    QPushButton* btnRandomSeed;

    // Les boutons d'action
    QPushButton* btnApply;
    QPushButton* btnCancel;

    explicit PopupRemplissage(QWidget* parent = nullptr) : QDialog(parent) {
        setWindowFlags(Qt::Tool | Qt::CustomizeWindowHint | Qt::WindowTitleHint);
        setWindowTitle("Options de Remplissage");

        QVBoxLayout* layout = new QVBoxLayout(this);

        // --- Helper Lambda pour créer des boutons carrés ---
        auto makeSquareBtn = [](const QString& text) {
            QPushButton* btn = new QPushButton(text);
            btn->setFixedSize(30, 30);
            return btn;
        };

        // --- Espacement ---
        QHBoxLayout* h1 = new QHBoxLayout();
        h1->addWidget(new QLabel("Espacement:"));
        btnSpacingMinus = makeSquareBtn("-");
        spinSpacing = new QSpinBox();
        spinSpacing->setRange(10, 500);
        spinSpacing->setValue(32);
        spinSpacing->setSingleStep(5); // Le pas quand on clique sur +/-
        spinSpacing->setButtonSymbols(QAbstractSpinBox::NoButtons); // Cache les mini-flèches
        spinSpacing->setAlignment(Qt::AlignCenter);
        btnSpacingPlus = makeSquareBtn("+");
        h1->addWidget(btnSpacingMinus);
        h1->addWidget(spinSpacing);
        h1->addWidget(btnSpacingPlus);
        layout->addLayout(h1);

        // --- Échelle ---
        QHBoxLayout* h2 = new QHBoxLayout();
        h2->addWidget(new QLabel("Échelle:"));
        btnScaleMinus = makeSquareBtn("-");
        spinScale = new QDoubleSpinBox();
        spinScale->setRange(0.1, 5.0);
        spinScale->setSingleStep(0.1);
        spinScale->setValue(1.0);
        spinScale->setButtonSymbols(QAbstractSpinBox::NoButtons);
        spinScale->setAlignment(Qt::AlignCenter);
        btnScalePlus = makeSquareBtn("+");
        h2->addWidget(btnScaleMinus);
        h2->addWidget(spinScale);
        h2->addWidget(btnScalePlus);
        layout->addLayout(h2);

        // --- Rotation ---
        QHBoxLayout* h3 = new QHBoxLayout();
        h3->addWidget(new QLabel("Rotation:"));
        btnRotationMinus = makeSquareBtn("-");
        spinRotation = new QDoubleSpinBox();
        spinRotation->setRange(0.0, 360.0);
        spinRotation->setSingleStep(15.0); // Tourne de 15 degrés par clic
        spinRotation->setValue(0.0);
        spinRotation->setButtonSymbols(QAbstractSpinBox::NoButtons);
        spinRotation->setAlignment(Qt::AlignCenter);
        btnRotationPlus = makeSquareBtn("+");
        h3->addWidget(btnRotationMinus);
        h3->addWidget(spinRotation);
        h3->addWidget(btnRotationPlus);
        layout->addLayout(h3);

        // --- Seed (Bouton Aléatoire) ---
        QHBoxLayout* h4 = new QHBoxLayout();
        h4->addWidget(new QLabel("Variation:"));
        btnRandomSeed = new QPushButton("Générer au hasard");
        h4->addWidget(btnRandomSeed);
        layout->addLayout(h4);

        // --- Ligne de séparation ---
        QFrame* line = new QFrame();
        line->setFrameShape(QFrame::HLine);
        line->setFrameShadow(QFrame::Sunken);
        layout->addWidget(line);

        // --- Boutons Appliquer/Annuler ---
        QHBoxLayout* hBtns = new QHBoxLayout();
        btnCancel = new QPushButton("Annuler");
        btnApply = new QPushButton("Appliquer");
        hBtns->addWidget(btnCancel);
        hBtns->addWidget(btnApply);
        layout->addLayout(hBtns);
    }

protected:
    void keyPressEvent(QKeyEvent *event) override {
        if (event->key() == Qt::Key_Enter || event->key() == Qt::Key_Return) {
            event->ignore();
        } else {
            QDialog::keyPressEvent(event);
        }
    }
};