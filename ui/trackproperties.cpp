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
#include <QSpinBox>


extern MainWindow* gloParent;

TrackProperties::TrackProperties(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::TrackProperties)
{
    ui->setupUi(this);
    curTrack = NULL;
    colorPicker = new QColorDialog(this);
    colorPicker->setOption(QColorDialog::ShowAlphaChannel, false);

    // LiquidFVD: train length, like the cars setting in NoLimits
    mCarsBox = new QSpinBox(this);
    mCarsBox->setRange(0, 100);
    mCarsBox->setSpecialValueText(tr("off (point at the train's middle)"));
    mCarsBox->setToolTip(tr("Number of cars per train. The speed is then computed from the mean height\n"
                            "of all cars, like a real train: it speeds up earlier over a crest and\n"
                            "later out of a valley. 0 = one point at the train's middle (FVD++)."));
    mCarSpacingBox = new QDoubleSpinBox(this);
    mCarSpacingBox->setRange(0.2, 20.);
    mCarSpacingBox->setDecimals(3);
    mCarSpacingBox->setSingleStep(0.1);
    mCarSpacingBox->setSuffix(" m");
    mCarSpacingBox->setToolTip(tr("Distance from one car's centre to the next.\n"
                                  "The NoLimits measuring script (LiquidFVD repo, tools/) prints it."));
    mTrainInfo = new QLabel(this);
    QGridLayout* grid = NULL;
    for(QGridLayout* g : findChildren<QGridLayout*>()) {
        if(g->indexOf(ui->resistanceBox) >= 0) { grid = g; break; }
    }
    if(grid) {
        int r = grid->rowCount();
        grid->addWidget(new QLabel(tr("Cars per train"), this), r, 0);
        grid->addWidget(mCarsBox, r, 1, 1, 2);
        grid->addWidget(new QLabel(tr("Car spacing"), this), r+1, 0);
        grid->addWidget(mCarSpacingBox, r+1, 1, 1, 2);
        grid->addWidget(mTrainInfo, r+2, 1, 1, 2);
    }
    connect(mCarsBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int){ updateTrainInfo(); });
    connect(mCarSpacingBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double){ updateTrainInfo(); });
}

void TrackProperties::updateTrainInfo()
{
    mCarSpacingBox->setEnabled(mCarsBox->value() > 1);
    if(mCarsBox->value() > 1)
        mTrainInfo->setText(tr("Train: %1 m from first to last car centre").arg((mCarsBox->value()-1)*mCarSpacingBox->value(), 0, 'f', 2));
    else
        mTrainInfo->setText(tr("Computed at the train's middle only"));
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
        int cars = mCarsBox->value() > 1 ? mCarsBox->value() : 0;
        if(t->iCars != cars || std::fabs(t->fCarSpacing - (float)mCarSpacingBox->value()) > 1e-5f) {
            t->iCars = cars;
            t->fCarSpacing = mCarSpacingBox->value();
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
    mCarsBox->setValue(_curTrack->trackData->iCars);
    mCarSpacingBox->setValue(_curTrack->trackData->fCarSpacing);
    updateTrainInfo();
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
