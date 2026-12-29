#pragma once
#include <QDialog>
class Overlay;
class QScrollArea;
struct PinDocument;

class LongEditor final : public QDialog {
public:
    LongEditor(Overlay *canvas,QScreen *screen,bool editingPin);
    void openDocument(const PinDocument &document);
    void reject() override;
private:
    Overlay *view;
    QScrollArea *scroll;
};
