/*
#    FVD++, an advanced coaster design tool for NoLimits
#    Copyright (C) 2012-2015, Stephan "Lenny" Alt <alt.stephan@web.de>
#
#    This program is free software: you can redistribute it and/or modify
#    it under the terms of the GNU General Public License as published by
#    the Free Software Foundation, either version 3 of the License, or
#    (at your option) any later version.
#
#    This program is distributed in the hope that it will be useful,
#    but WITHOUT ANY WARRANTY; without even the implied warranty of
#    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#    GNU General Public License for more details.
#
#    You should have received a copy of the GNU General Public License
#    along with this program. If not, see <http://www.gnu.org/licenses/>.
*/

#include "track.h"
#include "mainwindow.h"
#include "projectwidget.h"
#include "trackhandler.h"
#include "undoaction.h"
#include "undohandler.h"
#include "trackmesh.h"

#include "trackproperties.h"
#include "ui_trackproperties.h"
#include <QColorDialog>
#include <cmath>
#include <QGridLayout>
#include <QLabel>
#include <QDoubleSpinBox>
#include <QComboBox>
#include <QPushButton>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLineEdit>
#include <QSettings>
#include <QVariantMap>


extern MainWindow* gloParent;

TrackProperties::TrackProperties(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::TrackProperties)
{
    ui->setupUi(this);
    curTrack = NULL;
    colorPicker = new QColorDialog(this);
    colorPicker->setOption(QColorDialog::ShowAlphaChannel, false);

    // LiquidFVD: train length with presets
    mTrainPreset = new QComboBox(this);
    mTrainPreset->setToolTip(tr("Train presets. \"Universal train\": enter any length.\n"
                                "Your own presets are kept for all projects."));
    mTrainLengthBox = new QDoubleSpinBox(this);
    mTrainLengthBox->setRange(0., 200.);
    mTrainLengthBox->setDecimals(2);
    mTrainLengthBox->setSingleStep(0.5);
    mTrainLengthBox->setSuffix(" m");
    mTrainLengthBox->setSpecialValueText(tr("off (point at the train's middle)"));
    mTrainLengthBox->setToolTip(tr("Length of the train from buffer to buffer. The speed is then computed from the\n"
                                   "mean height of the whole train, like a real train. 0 = one point at the\n"
                                   "train's middle (FVD++). The NoLimits script in tools/nolimits prints the length."));
    mSavePresetButton = new QPushButton(tr("Save as Preset..."), this);
    mDeletePresetButton = new QPushButton(tr("Delete Preset"), this);
    QGridLayout* grid = NULL;
    for(QGridLayout* g : findChildren<QGridLayout*>()) {
        if(g->indexOf(ui->resistanceBox) >= 0) { grid = g; break; }
    }
    if(grid) {
        int r = grid->rowCount();
        grid->addWidget(new QLabel(tr("Train"), this), r, 0);
        grid->addWidget(mTrainPreset, r, 1, 1, 2);
        grid->addWidget(new QLabel(tr("Train length"), this), r+1, 0);
        grid->addWidget(mTrainLengthBox, r+1, 1, 1, 2);
        QHBoxLayout* buttons = new QHBoxLayout();
        buttons->addWidget(mSavePresetButton);
        buttons->addWidget(mDeletePresetButton);
        grid->addLayout(buttons, r+2, 1, 1, 2);
    }
    loadTrainPresets();
    connect(mTrainPreset, QOverload<int>::of(&QComboBox::activated), this, [this](int i){ trainPresetChosen(i); });
    connect(mTrainLengthBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double v){
        // typing a length that does not match the chosen preset: back to the universal train
        int i = mTrainPreset->currentIndex();
        if(i > 0 && std::fabs(mTrainPreset->itemData(i).toDouble() - v) > 1e-3) mTrainPreset->setCurrentIndex(0);
        mDeletePresetButton->setEnabled(mTrainPreset->currentIndex() > 0);
    });
    connect(mSavePresetButton, &QPushButton::clicked, this, [this](){ saveTrainPreset(); });
    connect(mDeletePresetButton, &QPushButton::clicked, this, [this](){ deleteTrainPreset(); });
}

// presets live in the app settings: name -> train length in m
void TrackProperties::loadTrainPresets(const QString& select)
{
    mTrainPreset->blockSignals(true);
    mTrainPreset->clear();
    mTrainPreset->addItem(tr("Universal train"), QVariant(-1.0));
    QSettings s("FVD++", "FVD");
    QVariantMap presets = s.value("trainPresets").toMap();
    for(auto it = presets.constBegin(); it != presets.constEnd(); ++it) {
        mTrainPreset->addItem(QString("%1  (%2 m)").arg(it.key()).arg(it.value().toDouble(), 0, 'f', 2), it.value());
        mTrainPreset->setItemData(mTrainPreset->count()-1, it.key(), Qt::UserRole+1);
    }
    int sel = 0;
    for(int i = 1; i < mTrainPreset->count(); ++i) {
        if(!select.isEmpty() ? mTrainPreset->itemData(i, Qt::UserRole+1).toString() == select
                             : std::fabs(mTrainPreset->itemData(i).toDouble() - mTrainLengthBox->value()) < 1e-3) { sel = i; break; }
    }
    mTrainPreset->setCurrentIndex(sel);
    mTrainPreset->blockSignals(false);
    mDeletePresetButton->setEnabled(sel > 0);
}

void TrackProperties::trainPresetChosen(int index)
{
    if(index > 0) mTrainLengthBox->setValue(mTrainPreset->itemData(index).toDouble());
    mDeletePresetButton->setEnabled(index > 0);
}

void TrackProperties::saveTrainPreset()
{
    bool ok = false;
    QString name = QInputDialog::getText(this, tr("Save Train Preset"),
                       tr("Name for a %1 m train (e.g. \"Eurofighter 2 cars\"):").arg(mTrainLengthBox->value(), 0, 'f', 2),
                       QLineEdit::Normal, QString(), &ok).trimmed();
    if(!ok || name.isEmpty()) return;
    QSettings s("FVD++", "FVD");
    QVariantMap presets = s.value("trainPresets").toMap();
    presets[name] = mTrainLengthBox->value();
    s.setValue("trainPresets", presets);
    loadTrainPresets(name);
}

void TrackProperties::deleteTrainPreset()
{
    int i = mTrainPreset->currentIndex();
    if(i <= 0) return;
    QString name = mTrainPreset->itemData(i, Qt::UserRole+1).toString();
    QSettings s("FVD++", "FVD");
    QVariantMap presets = s.value("trainPresets").toMap();
    presets.remove(name);
    s.setValue("trainPresets", presets);
    loadTrainPresets();
}

TrackProperties::~TrackProperties()
{
    delete colorPicker;
    delete ui;
}


void TrackProperties::on_frictionBox_valueChanged(double)
{
}

void TrackProperties::on_heartlineBox_valueChanged(double)
{
}

void TrackProperties::on_defaultColorButton_released()
{
    colorPicker->setCurrentColor(curTrack->trackColors[0]);
    colorPicker->open(this, SLOT(ondefaultColor_received()));
}

void TrackProperties::ondefaultColor_received()
{
    curTrack->trackColors[0] = colorPicker->selectedColor();
    QPalette palette = ui->defaultColorButton->palette();
    palette.setColor(QPalette::ButtonText, curTrack->trackColors[0]);
    ui->defaultColorButton->setPalette(palette);
    curTrack->trackData->hasChanged = true;
}

void TrackProperties::on_sectionColorButton_released()
{
    colorPicker->setCurrentColor(curTrack->trackColors[1]);
    colorPicker->open(this, SLOT(onsectionColor_received()));
}

void TrackProperties::onsectionColor_received()
{
    curTrack->trackColors[1] = colorPicker->selectedColor();
    QPalette palette = ui->sectionColorButton->palette();
    palette.setColor(QPalette::ButtonText, curTrack->trackColors[1]);
    ui->sectionColorButton->setPalette(palette);
    curTrack->trackData->hasChanged = true;
}

void TrackProperties::on_transitionColorButton_released()
{
    colorPicker->setCurrentColor(curTrack->trackColors[2]);
    colorPicker->open(this, SLOT(ontransitionColor_received()));
}

void TrackProperties::ontransitionColor_received()
{
    curTrack->trackColors[2] = colorPicker->selectedColor();
    QPalette palette = ui->transitionColorButton->palette();
    palette.setColor(QPalette::ButtonText, curTrack->trackColors[2]);
    ui->transitionColorButton->setPalette(palette);
    curTrack->trackData->hasChanged = true;
}

void TrackProperties::on_drawBox_currentIndexChanged(int index)
{
    curTrack->trackData->drawHeartline = index;
}

void TrackProperties::on_styleBox_currentIndexChanged(int)
{
}

void TrackProperties::on_wireframeBox_stateChanged(int)
{
}

void TrackProperties::on_buttonBox_accepted()
{
    if(curTrack->trackData->fFriction != ui->frictionBox->value()) {
        curTrack->trackData->fFriction = ui->frictionBox->value();
        curTrack->trackData->updateTrack(0, 0);

        if(!curTrack->mUndoHandler->busy) {
            undoAction* temp = new undoAction(curTrack, changeTrackFriction);
            temp->toValue = QVariant(ui->frictionBox->value());
            curTrack->mUndoHandler->addAction(temp);
            gloParent->setUndoButtons();
        }
    }

    {
        track* t = curTrack->trackData;
        float len = mTrainLengthBox->value() > 0.5 ? (float)mTrainLengthBox->value() : 0.f;
        if(std::fabs(t->fTrainLength - len) > 1e-4f) {
            t->fTrainLength = len;
            t->updateTrack(0, 0);
            t->hasChanged = true;
        }
    }

    if(curTrack->trackData->fResistance != ui->resistanceBox->value()*1e-5) {
        curTrack->trackData->fResistance = ui->resistanceBox->value()*1e-5;
        curTrack->trackData->updateTrack(0, 0);

        if(!curTrack->mUndoHandler->busy) {
            undoAction* temp = new undoAction(curTrack, changeTrackResistance);
            temp->toValue = QVariant(ui->resistanceBox->value()*1e-5);
            curTrack->mUndoHandler->addAction(temp);
            gloParent->setUndoButtons();
        }
    }


    if(curTrack->trackData->fHeart != ui->heartlineBox->value()) {
        mnode* anchor = curTrack->trackData->anchorNode;
        glm::vec3 temp = anchor->vPosHeart(curTrack->trackData->fHeart);
        float roll = anchor->fRoll*F_PI/180;
        float pitch = anchor->getPitch()*F_PI/180;
        float yaw = curTrack->trackData->startYaw*F_PI/180;
        float x = -cos(yaw)*temp.z+sin(yaw)*temp.x+curTrack->trackData->startPos.x;
        float y = temp.y+curTrack->trackData->startPos.y;
        float z = cos(yaw)*temp.x+sin(yaw)*temp.z+curTrack->trackData->startPos.z;

        undoAction *tempx, *tempy, *tempz;
        if(!curTrack->mUndoHandler->busy) {
            tempx = new undoAction(curTrack, changeAnchorPosX);
            tempx->fromValue = QVariant(curTrack->trackData->startPos.x);

            tempy = new undoAction(curTrack, changeAnchorPosY);
            tempy->fromValue = QVariant(curTrack->trackData->startPos.y);
            tempy->nextAction = tempx;

            tempz = new undoAction(curTrack, changeAnchorPosZ);
            tempz->fromValue = QVariant(curTrack->trackData->startPos.z);
            tempz->nextAction = tempy;
        }

        curTrack->trackData->fHeart = ui->heartlineBox->value();

        curTrack->trackData->startPos.x = -(cos(yaw)*sin(pitch)*cos(roll)+sin(yaw)*sin(roll))*curTrack->trackData->fHeart + x;
        curTrack->trackData->startPos.y = (cos(pitch)*cos(roll))*curTrack->trackData->fHeart + y;
        curTrack->trackData->startPos.z = (sin(yaw)*sin(pitch)*cos(roll)-cos(yaw)*sin(roll))*curTrack->trackData->fHeart + z;

        curTrack->trackData->updateTrack(0, 0);
        if(!curTrack->mUndoHandler->busy) {
            tempx->toValue = QVariant(curTrack->trackData->startPos.x);
            tempy->toValue = QVariant(curTrack->trackData->startPos.y);
            tempz->toValue = QVariant(curTrack->trackData->startPos.z);

            undoAction* temp = new undoAction(curTrack, changeTrackHeartline);
            temp->toValue = QVariant(ui->heartlineBox->value());
            temp->nextAction = tempz;
            curTrack->mUndoHandler->addAction(temp);
            gloParent->setUndoButtons();
        }
    }


    if(curTrack->trackData->style != (enum trackStyle)ui->styleBox->currentIndex()) {
        curTrack->trackData->style = (enum trackStyle)ui->styleBox->currentIndex();
        curTrack->mMesh->buildMeshes(0);
        curTrack->trackData->hasChanged = true;
    }

    if(curTrack->mMesh->isWireframe != ui->wireframeBox->isChecked()) {
        curTrack->mMesh->isWireframe = ui->wireframeBox->isChecked();
        curTrack->mMesh->buildMeshes(0);
        curTrack->trackData->hasChanged = true;
    }

}

void TrackProperties::on_buttonBox_rejected()
{
    return;
}

void TrackProperties::openForTrack(trackHandler* _curTrack)
{
    mTrainLengthBox->blockSignals(true);
    mTrainLengthBox->setValue(_curTrack->trackData->fTrainLength);
    mTrainLengthBox->blockSignals(false);
    loadTrainPresets();
    if(_curTrack != curTrack) {
        curTrack = _curTrack;

        ui->frictionBox->setValue(curTrack->trackData->fFriction);
        ui->heartlineBox->setValue(curTrack->trackData->fHeart);
        ui->resistanceBox->setValue(curTrack->trackData->fResistance*1e5);

        QPalette palette = ui->defaultColorButton->palette();
        palette.setColor(QPalette::ButtonText, curTrack->trackColors[0]);
        ui->defaultColorButton->setPalette(palette);
        palette.setColor(QPalette::ButtonText, curTrack->trackColors[1]);
        ui->sectionColorButton->setPalette(palette);
        palette.setColor(QPalette::ButtonText, curTrack->trackColors[2]);
        ui->transitionColorButton->setPalette(palette);

        ui->drawBox->setCurrentIndex(curTrack->trackData->drawHeartline);
        ui->styleBox->setCurrentIndex(curTrack->trackData->style);
        ui->wireframeBox->setChecked(curTrack->mMesh->isWireframe);

    }
    this->show();
}
