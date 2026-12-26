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

#include "trackwidget.h"
#include <QSettings>
#include <QSplitter>
#include "graphwidget.h"
#include "ui_trackwidget.h"
#include "optionsmenu.h"
#include "undohandler.h"
#include "mainwindow.h"
#include "trackmesh.h"
#include <QMenu>
#include <cmath>
#include <QKeyEvent>
#include <QPushButton>
#include <QFrame>
#include <QLabel>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QFormLayout>
#include <QComboBox>
#include <QVBoxLayout>
#include "secstraight.h"

extern MainWindow* gloParent;

// LiquidFVD: section list and section settings share the panel through a splitter - drag the
// handle to give either part more room. The split is remembered for all tracks.
void trackWidget::buildSideSplitter()
{
    QVBoxLayout* main = ui->verticalLayout;
    main->removeWidget(ui->sectionListWidget);
    main->removeItem(ui->buttonFrame);
    main->removeWidget(ui->scrollArea);

    QWidget* lower = new QWidget(this);
    QVBoxLayout* lowerLayout = new QVBoxLayout(lower);
    lowerLayout->setContentsMargins(0, 0, 0, 0);
    lowerLayout->setSpacing(main->spacing());
    lowerLayout->addLayout(ui->buttonFrame);
    lowerLayout->addWidget(ui->scrollArea, 1);

    // the settings may now take as much height as the user gives them
    ui->scrollArea->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    ui->scrollArea->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
    ui->scrollAreaWidgetContents->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Minimum);
    ui->sectionListWidget->setMinimumHeight(60);

    mSideSplitter = new QSplitter(Qt::Vertical, this);
    mSideSplitter->setChildrenCollapsible(false);
    mSideSplitter->setHandleWidth(6);
    mSideSplitter->addWidget(ui->sectionListWidget);
    mSideSplitter->addWidget(lower);
    mSideSplitter->setStretchFactor(0, 1);
    mSideSplitter->setStretchFactor(1, 1);
    main->addWidget(mSideSplitter);

    QSettings settings("FVD++", "FVD");
    QByteArray state = settings.value("ui/sideSplitter").toByteArray();
    if(!state.isEmpty()) mSideSplitter->restoreState(state);
    else mSideSplitter->setSizes(QList<int>() << 300 << 420);
    connect(mSideSplitter, &QSplitter::splitterMoved, this, [this](int, int) {
        QSettings s("FVD++", "FVD");
        s.setValue("ui/sideSplitter", mSideSplitter->saveState());
    });
}

trackWidget::trackWidget(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::trackWidget)
{
    phantomChanges = false;
    ui->setupUi(this);
    buildSideSplitter();
    buildLaunchFrame();
    buildDriveFrame();
    //track = new trackHandler("blubb", 255);

    ui->sectionListWidget->setItemDelegateForColumn(0, new NoEditDelegate(this));
    ui->sectionListWidget->setItemDelegateForColumn(2, new NoEditDelegate(this));

    ui->sectionListWidget->setColumnWidth(0, 30);
    ui->sectionListWidget->setColumnWidth(1, 140);
    ui->sectionListWidget->setColumnWidth(2, 120);
    selSection = NULL;

    //sectionHandler* newSec = new sectionHandler(track->trackData, anchor, sectionList.size());
    //sectionList.append(newSec);
    //ui->sectionListWidget->addTopLevelItem(newSec->listItem);

    ui->rLabel->setText(QChar(0x03a6));
    ui->pLabel->setText(QChar(0x0398));
    ui->jLabel->setText(QChar(0x03a8));

    smoothScreen = NULL;

    //ui->sectionListWidget->sizePolicy().setVerticalPolicy((QSizePolicy::Policy)15);//(QSizePolicy::GrowFlag | QSizePolicy::ShrinkFlag));

   // on_sectionListWidget_itemSelectionChanged();
}

trackWidget::trackWidget(QWidget *parent, trackHandler* _track) :
    QWidget(parent),
    ui(new Ui::trackWidget)
{
    phantomChanges = false;
    ui->setupUi(this);
    buildSideSplitter();
    buildLaunchFrame();
    buildDriveFrame();
    inTrack = _track;

    ui->sectionListWidget->setItemDelegateForColumn(0, new NoEditDelegate(this));
    ui->sectionListWidget->setItemDelegateForColumn(2, new NoEditDelegate(this));

    ui->sectionListWidget->setColumnWidth(0, 30);
    ui->sectionListWidget->setColumnWidth(1, 140);
    ui->sectionListWidget->setColumnWidth(2, 120);
    selSection = NULL;

    sectionHandler* newSec = new sectionHandler(inTrack->trackData, anchor, sectionList.size());
    sectionList.append(newSec);
    ui->sectionListWidget->addTopLevelItem(newSec->listItem);

    ui->rLabel->setText(QChar(0x03a6));
    ui->pLabel->setText(QChar(0x0398));
    ui->jLabel->setText(QChar(0x03a8));

    ui->pitchChangeLabel->setText(QString("d%1/dt").arg(QChar(0x0398)));
    ui->yawChangeLabel->setText(QString("d%1/dt").arg(QChar(0x03a8)));

    smoothScreen = NULL;
    inTrack->trackData->smoother = smoothScreen;

    //connect(this, SIGNAL(done()), this, SLOT(update()));

    //ui->smoothButton->hide();

    on_sectionListWidget_itemSelectionChanged();
}

trackWidget::~trackWidget()
{
    inTrack->trackWidgetItem = NULL;
    inTrack->tabId = -1;
    delete ui->sectionListWidget->itemDelegateForColumn(0);
    delete ui->sectionListWidget->itemDelegateForColumn(2);
    delete ui;
}

void trackWidget::on_addButton_released()
{
    QMenu *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);

    menu->addAction("Straight Section", this, SLOT(addStraightSec()));
    menu->addAction("Curved Section", this, SLOT(addCurvedSec()));
    menu->addAction("Force Section", this, SLOT(addForceSec()));
    menu->addAction("Geometric Section", this, SLOT(addGeometricSec()));
    menu->addSeparator();
    menu->addAction("Launch Section", this, SLOT(addLaunchSec()));
    menu->addAction("Brake Run", this, SLOT(addBrakeSec()));
    menu->addAction("Tilt Track", this, SLOT(addTiltSec()));

    menu->popup(this->cursor().pos());
}

void trackWidget::addStraightSec()
{
    /*undoAction* temp = new undoAction(inTrack, appendSegment);
    temp->toValue = QVariant(straight);
    temp->fromValue = QVariant(straight);
    temp->sectionNumber++;
    gloParent->project->trackWorker->queueAction(temp);*/


    addSection(straight);
}

void trackWidget::addCurvedSec()
{
    addSection(curved);
}

void trackWidget::addForceSec()
{
    addSection(forced);
}

void trackWidget::addGeometricSec()
{
    addSection(geometric);
}

void trackWidget::addSection(secType _type)
{
    sectionHandler* newSec = new sectionHandler(inTrack->trackData, _type, sectionList.size());
    this->inTrack->trackData->updateTrack(newSec->sectionData, 0);

    sectionList.append(newSec);
    ui->sectionListWidget->addTopLevelItem(newSec->listItem);
    ui->sectionListWidget->clearSelection();
    newSec->listItem->setSelected(true);

    inTrack->graphWidgetItem->redrawGraphs();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, appendSegment);
        temp->toValue = QVariant(_type);
        temp->fromValue = QVariant(_type);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::appendStraightSec()
{
    appendSection(straight);
}

void trackWidget::appendCurvedSec()
{
    appendSection(curved);
}

void trackWidget::appendForceSec()
{
    appendSection(forced);
}

void trackWidget::appendGeometricSec()
{
    appendSection(geometric);
}

void trackWidget::appendSection(secType _type)
{
    int index;
    if(!selSection) index = 1;
    else index =selSection->type == anchor ? 1 : inTrack->trackData->getSectionNumber(selSection->sectionData)+2;
    sectionHandler* newSec = new sectionHandler(inTrack->trackData, _type, index);
    sectionList.insert(index, newSec);
    ui->sectionListWidget->insertTopLevelItem(index, newSec->listItem);
    this->inTrack->trackData->updateTrack(newSec->sectionData, 0);
    this->inTrack->trackData->activeSection = newSec->sectionData;
    selSection = newSec;

    //emit done();

    inTrack->graphWidgetItem->redrawGraphs();
    updateSectionIDs();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, appendSegment);
        temp->toValue = QVariant(_type);
        temp->fromValue = QVariant(_type);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::updateSectionIDs()
{
    for(int i = 0; i < sectionList.size(); ++i) {
        sectionList[i]->updateID(i);
    }
    refreshSectionLabels();
}

// ---------------------------------------------------------------------------
//  Launch / brake sections
// ---------------------------------------------------------------------------

void trackWidget::addLaunchSec()    { addSpeedSection(1, false); }
void trackWidget::addBrakeSec()     { addSpeedSection(2, false); }
void trackWidget::appendLaunchSec() { addSpeedSection(1, true); }
void trackWidget::appendBrakeSec()  { addSpeedSection(2, true); }
void trackWidget::addTiltSec()      { addSpeedSection(3, false); }
void trackWidget::appendTiltSec()   { addSpeedSection(3, true); }

void trackWidget::addSpeedSection(int kind, bool append)
{
    bool wasBusy = inTrack->mUndoHandler->busy;
    inTrack->mUndoHandler->busy = true;          // recorded below as one launch/brake step
    if(append) appendSection(straight);
    else addSection(straight);
    inTrack->mUndoHandler->busy = wasBusy;

    section* sec = inTrack->trackData->activeSection;
    if(!sec) return;
    float vIn = sec->lNodes.size() ? sec->lNodes[0].fVel : 10.f;
    sec->iLaunch = kind;
    if(kind == 1) {
        sec->fAccel = 1.2f*F_G;
        sec->fVel = qMax(vIn + 15.f, 100.f/3.6f);   // default: + 54 km/h, at least 100 km/h
    } else if(kind == 2) {
        sec->fAccel = 0.6f*F_G;
        sec->fVel = qMax(0.f, vIn*0.5f);
    } else {
        sec->fVel = 0.f;
        sec->fHoldTime = 1.f;
        sec->fTiltAngle = 90.f;
        sec->fTiltTime = 3.f;
    }
    sec->sName = kind == 1 ? QString("Launch") : kind == 2 ? QString("Brake Run") : QString("Tilt");
    if(kind == 3) {
        sec->rollFunc->setMaxArgument(12.f);          // tilt track length; the train's middle starts at its middle
    } else {
        // default length: just long enough to reach the target speed
        float needed = ((secstraight*)sec)->launchLength();
        sec->rollFunc->setMaxArgument(qMax(1.f, std::ceil(needed*10.f)/10.f));
    }
    inTrack->trackData->updateTrack(sec, 0);
    setNames();
    refreshSectionLabels();
    // select the new section in the list, so the next "Append" goes after it (and not after the
    // section that was selected before)
    if(selSection && selSection->listItem && ui->sectionListWidget->currentItem() != selSection->listItem) {
        bool oldP = phantomChanges;
        phantomChanges = true;
        ui->sectionListWidget->blockSignals(true);
        ui->sectionListWidget->setCurrentItem(selSection->listItem);
        ui->sectionListWidget->blockSignals(false);
        phantomChanges = oldP;
    }
    on_sectionListWidget_itemSelectionChanged();
    inTrack->graphWidgetItem->redrawGraphs();
    gloParent->updateInfoPanel();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, appendSegment);
        temp->toValue = QVariant(100 + kind);       // >= 100: launch / brake (see undoAction redo)
        temp->fromValue = QVariant(100 + kind);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::refreshSectionLabels()
{
    bool oldP = phantomChanges;
    phantomChanges = true;
    for(int i = 0; i < sectionList.size(); ++i) {
        section* sec = sectionList[i]->sectionData;
        if(!sec || sectionList[i]->type != straight) continue;
        sectionList[i]->listItem->setText(2, sec->isLaunch() ? QString("Launch") : sec->isBrake() ? QString("Brake Run") : sec->isTilt() ? QString("Tilt") : QString("Straight"));
    }
    phantomChanges = oldP;
}

void trackWidget::buildDriveFrame()
{
    mDriveFrame = new QFrame(this);
    mDriveFrame->setFrameShape(ui->straightFrame->frameShape());
    mDriveFrame->setFrameShadow(ui->straightFrame->frameShadow());
    QFormLayout* form = new QFormLayout(mDriveFrame);
    QLabel* title = new QLabel(tr("Drive (fixed speed)"), mDriveFrame);
    QFont bf = title->font();
    bf.setBold(true);
    title->setFont(bf);
    title->setToolTip(tr("A fixed speed is a drive: slower trains are pushed up to the speed,\n"
                         "gravity still acts - over a lift crest the train speeds up freely."));
    form->addRow(title);
    mDriveMode = new QComboBox(mDriveFrame);
    mDriveMode->addItem(tr("Drive (physics keeps running)"));
    mDriveMode->addItem(tr("Hard fixed speed (like FVD++)"));
    form->addRow(tr("Mode"), mDriveMode);
    mDriveAccel = new QDoubleSpinBox(mDriveFrame);
    mDriveAccel->setDecimals(2);
    mDriveAccel->setRange(0.01, 10.);
    mDriveAccel->setSingleStep(0.1);
    mDriveAccel->setSuffix(" g");
    mDriveAccel->setKeyboardTracking(false);
    mDriveAccel->setToolTip(tr("How hard the drive pushes a slower train up to the speed (chain lift: high, e.g. 2 g;\n"
                               "friction wheels: lower)."));
    form->addRow(tr("Drive force"), mDriveAccel);
    mDriveBrake = new QDoubleSpinBox(mDriveFrame);
    mDriveBrake->setDecimals(2);
    mDriveBrake->setRange(0., 10.);
    mDriveBrake->setSingleStep(0.05);
    mDriveBrake->setSuffix(" g");
    mDriveBrake->setKeyboardTracking(false);
    mDriveBrake->setToolTip(tr("How hard a faster train is braked back to the speed.\n"
                               "0 = runs free (chain lift over the crest); > 0 e.g. friction wheels / trims."));
    form->addRow(tr("Brake factor"), mDriveBrake);
    QWidget* host = ui->straightFrame->parentWidget();
    QBoxLayout* box = host ? qobject_cast<QBoxLayout*>(host->layout()) : NULL;
    if(box) box->insertWidget(box->indexOf(ui->advancedFrame) + 1, mDriveFrame);
    mDriveFrame->hide();
    connect(mDriveMode, QOverload<int>::of(&QComboBox::currentIndexChanged), [this](int){ driveParamsChanged(); });
    connect(mDriveAccel, QOverload<double>::of(&QDoubleSpinBox::valueChanged), [this](double){ driveParamsChanged(); });
    connect(mDriveBrake, QOverload<double>::of(&QDoubleSpinBox::valueChanged), [this](double){ driveParamsChanged(); });
}

void trackWidget::setupDriveFrame()
{
    section* sec = selSection ? selSection->sectionData : NULL;
    bool show = sec && !sec->bSpeed && !sec->isSpeedSection()
            && (sec->type == straight || sec->type == curved || sec->type == forced || sec->type == geometric);
    mDriveFrame->setVisible(show);
    if(!show) return;
    bool oldP = phantomChanges;
    phantomChanges = true;
    mDriveMode->setCurrentIndex(sec->iDriveMode);
    mDriveAccel->setValue(sec->fDriveAccel/F_G);
    mDriveBrake->setValue(sec->fDriveBrake/F_G);
    mDriveAccel->setEnabled(sec->iDriveMode == 0);
    mDriveBrake->setEnabled(sec->iDriveMode == 0);
    phantomChanges = oldP;
}

void trackWidget::setAllDriveModes(int mode)
{
    track* t = inTrack->trackData;
    for(section* s: t->lSections) s->iDriveMode = mode;
    t->hasChanged = true;
    t->updateTrack(0, 0);
    setupDriveFrame();
    updateSectionFrame();
    gloParent->updateInfoPanel();
    inTrack->graphWidgetItem->redrawGraphs();
}

void trackWidget::driveParamsChanged()
{
    if(phantomChanges) return;
    section* sec = inTrack->trackData->activeSection;
    if(!sec) return;
    sec->iDriveMode = mDriveMode->currentIndex();
    sec->fDriveAccel = mDriveAccel->value()*F_G;
    sec->fDriveBrake = mDriveBrake->value()*F_G;
    mDriveAccel->setEnabled(sec->iDriveMode == 0);
    mDriveBrake->setEnabled(sec->iDriveMode == 0);
    inTrack->trackData->hasChanged = true;
    inTrack->trackData->updateTrack(sec, 0);
    updateSectionFrame();
    gloParent->updateInfoPanel();
    inTrack->graphWidgetItem->redrawGraphs();
}

void trackWidget::buildLaunchFrame()
{
    mLaunchFrame = new QFrame(this);
    mLaunchFrame->setFrameShape(ui->straightFrame->frameShape());
    mLaunchFrame->setFrameShadow(ui->straightFrame->frameShadow());
    QVBoxLayout* v = new QVBoxLayout(mLaunchFrame);
    mLaunchTitle = new QLabel(mLaunchFrame);
    QFont bf = mLaunchTitle->font();
    bf.setBold(true);
    mLaunchTitle->setFont(bf);
    v->addWidget(mLaunchTitle);

    QFormLayout* form = new QFormLayout();
    mLaunchSpeed = new QDoubleSpinBox(mLaunchFrame);
    mLaunchSpeed->setDecimals(1);
    mLaunchSpeed->setRange(0., 1000.);
    mLaunchSpeed->setKeyboardTracking(false);
    mLaunchAccel = new QDoubleSpinBox(mLaunchFrame);
    mLaunchAccel->setDecimals(2);
    mLaunchAccel->setRange(0.05, 10.);
    mLaunchAccel->setSingleStep(0.05);
    mLaunchAccel->setSuffix(" g");
    mLaunchAccel->setKeyboardTracking(false);
    mLaunchLength = new QDoubleSpinBox(mLaunchFrame);
    mLaunchLength->setDecimals(1);
    mLaunchLength->setRange(0.1, 10000.);
    mLaunchLength->setKeyboardTracking(false);
    mLaunchLength->setToolTip(tr("Length of the section. Too short: it ends at the speed reached so far.\n"
                                 "Longer than needed: the train keeps the target speed for the rest."));
    mLaunchFromZero = new QCheckBox(tr("Start from Zero"), mLaunchFrame);
    mLaunchFromZero->setToolTip(tr("The train starts at standstill (e.g. a launch out of the station)\n"
                                   "instead of with the speed it arrives with."));
    form->addRow(tr("Target speed"), mLaunchSpeed);
    form->addRow(tr("Acceleration"), mLaunchAccel);
    form->addRow(tr("Length"), mLaunchLength);
    mLaunchHold = new QDoubleSpinBox(mLaunchFrame);
    mLaunchHold->setDecimals(2);
    mLaunchHold->setRange(0., 600.);
    mLaunchHold->setSingleStep(0.5);
    mLaunchHold->setSuffix(" s");
    mLaunchHold->setKeyboardTracking(false);
    mLaunchHold->setToolTip(tr("How long the brake holds the train after the tipping before it lets go."));
    mTiltAngle = new QDoubleSpinBox(mLaunchFrame);
    mTiltAngle->setDecimals(1);
    mTiltAngle->setRange(-180., 180.);
    mTiltAngle->setSingleStep(5.);
    mTiltAngle->setSuffix(QString(" ") + QChar(0x00b0));
    mTiltAngle->setKeyboardTracking(false);
    mTiltAngle->setToolTip(tr("How far the track tips over around the train's middle.\n"
                              "90 = from level to straight down; negative tips the nose up; 0 = no tipping."));
    mTiltTime = new QDoubleSpinBox(mLaunchFrame);
    mTiltTime->setDecimals(2);
    mTiltTime->setRange(0., 120.);
    mTiltTime->setSingleStep(0.5);
    mTiltTime->setSuffix(" s");
    mTiltTime->setKeyboardTracking(false);
    mTiltTime->setToolTip(tr("How long the tipping takes (smooth start and stop)."));
    form->addRow(tr("Tilt angle"), mTiltAngle);
    mSequenceTime = new QDoubleSpinBox(mLaunchFrame);
    mSequenceTime->setDecimals(1);
    mSequenceTime->setRange(0., 600.);
    mSequenceTime->setSingleStep(1.);
    mSequenceTime->setSuffix(" s");
    mSequenceTime->setSpecialValueText(tr("off"));
    mSequenceTime->setKeyboardTracking(false);
    mSequenceTime->setToolTip(tr("Time from driving onto the tilt track until the release (e.g. 40 s).\n"
                                 "The train drives in, brakes to a stop with its middle at the track's middle,\n"
                                 "waits, tips and is held - the waiting fills up the sequence time.\n"
                                 "off = no waiting: entry + tilt time + hold time."));
    form->addRow(tr("Sequence time"), mSequenceTime);
    form->addRow(tr("Tilt time"), mTiltTime);
    form->addRow(tr("Hold time"), mLaunchHold);
    form->addRow(QString(), mLaunchFromZero);
    v->addLayout(form);

    mLaunchInfo = new QLabel(mLaunchFrame);
    mLaunchInfo->setWordWrap(true);
    mLaunchInfo->setTextInteractionFlags(Qt::TextSelectableByMouse);
    v->addWidget(mLaunchInfo);

    // sits directly below the straight-section frame
    QWidget* host = ui->straightFrame->parentWidget();
    QBoxLayout* box = host ? qobject_cast<QBoxLayout*>(host->layout()) : NULL;
    if(box) box->insertWidget(box->indexOf(ui->straightFrame) + 1, mLaunchFrame);
    mLaunchFrame->hide();

    connect(mLaunchSpeed, QOverload<double>::of(&QDoubleSpinBox::valueChanged), [this](double){ launchParamsChanged(); });
    connect(mLaunchAccel, QOverload<double>::of(&QDoubleSpinBox::valueChanged), [this](double){ launchParamsChanged(); });
    connect(mLaunchLength, QOverload<double>::of(&QDoubleSpinBox::valueChanged), [this](double){ launchParamsChanged(); });
    connect(mLaunchHold, QOverload<double>::of(&QDoubleSpinBox::valueChanged), [this](double){ launchParamsChanged(); });
    connect(mTiltAngle, QOverload<double>::of(&QDoubleSpinBox::valueChanged), [this](double){ launchParamsChanged(); });
    connect(mTiltTime, QOverload<double>::of(&QDoubleSpinBox::valueChanged), [this](double){ launchParamsChanged(); });
    connect(mSequenceTime, QOverload<double>::of(&QDoubleSpinBox::valueChanged), [this](double){ launchParamsChanged(); });
    connect(mLaunchFromZero, &QCheckBox::toggled, [this](bool){ launchParamsChanged(); });
}

void trackWidget::setupLaunchFrame()
{
    section* sec = selSection ? selSection->sectionData : NULL;
    if(!sec || !sec->isSpeedSection()) return;
    bool oldP = phantomChanges;
    phantomChanges = true;
    mLaunchTitle->setText(sec->isLaunch() ? tr("Launch") : tr("Brake Run"));
    mLaunchSpeed->setSuffix(" " + gloParent->mOptions->getSpeedString().trimmed());
    mLaunchSpeed->setValue(sec->fVel*gloParent->mOptions->getSpeedFactor());
    mLaunchAccel->setValue(sec->fAccel/F_G);
    mLaunchLength->setSuffix(" " + gloParent->mOptions->getLengthString().trimmed());
    mLaunchLength->setValue(sec->fHLength*gloParent->mOptions->getLengthFactor());
    mLaunchFrame->findChild<QFormLayout*>()->labelForField(mLaunchAccel)->setProperty("text", sec->isLaunch() ? tr("Acceleration") : tr("Deceleration"));
    mLaunchFromZero->setChecked(sec->bFromZero);
    mLaunchFromZero->setVisible(sec->isLaunch());
    mLaunchHold->setValue(sec->fHoldTime);
    mTiltAngle->setValue(sec->fTiltAngle);
    mTiltTime->setValue(sec->fTiltTime);
    mSequenceTime->setValue(sec->fSequenceTime);
    {
        bool tilt = sec->isTilt();
        QFormLayout* form = mLaunchFrame->findChild<QFormLayout*>();
        QWidget* speedWidgets[] = { mLaunchSpeed, mLaunchAccel };
        for(QWidget* wdg : speedWidgets) {
            wdg->setVisible(!tilt);
            if(form->labelForField(wdg)) form->labelForField(wdg)->setVisible(!tilt);
        }
        QWidget* tiltWidgets[] = { mLaunchHold, mTiltAngle, mTiltTime, mSequenceTime };
        for(QWidget* wdg : tiltWidgets) {
            wdg->setVisible(tilt);
            if(form->labelForField(wdg)) form->labelForField(wdg)->setVisible(tilt);
        }
        if(tilt) mLaunchTitle->setText(tr("Tilt Track"));
    }
    phantomChanges = oldP;
    updateLaunchInfo();
}

void trackWidget::updateLaunchInfo()
{
    section* sec = selSection ? selSection->sectionData : NULL;
    if(!sec || !sec->isSpeedSection() || sec->type != straight) return;
    secstraight* st = (secstraight*)sec;
    float f = gloParent->mOptions->getSpeedFactor();
    if(sec->isTilt()) {
        QString unit = gloParent->mOptions->getSpeedString().trimmed();
        float vEnd = sec->lNodes.size() ? sec->lNodes.last().fVel : 0.f;
        float tRoll = (sec->lNodes.size() - 1 - sec->iReleaseNode)/F_HZ;
        float tEntry = sec->iMiddleNode/F_HZ;
        float tWait = (sec->iTipStart - sec->iMiddleNode)/F_HZ;
        float tRelease = sec->iReleaseNode/F_HZ;
        float vIn = sec->lNodes.size() ? sec->lNodes[0].fVel : 0.f;
        mLaunchInfo->setStyleSheet(QString());
        QString text = tr("Drives in at %1 %2 and stops after %3 s with its middle at the track's middle, "
                          "waits %4 s, tips %5%6 in %7 s, held %8 s: released %9 s after entry. "
                          "Rolls from 0 and leaves at %10 %2 after %11 s.")
                       .arg(vIn*f, 0, 'f', 1).arg(unit).arg(tEntry, 0, 'f', 1).arg(tWait, 0, 'f', 1)
                       .arg(sec->fTiltAngle, 0, 'f', 0).arg(QChar(0x00b0)).arg(sec->fTiltTime, 0, 'f', 1)
                       .arg(sec->fHoldTime, 0, 'f', 1).arg(tRelease, 0, 'f', 1)
                       .arg(vEnd*f, 0, 'f', 1).arg(qMax(0.f, tRoll), 0, 'f', 2);
        if(sec->fSequenceTime > 0.f && tRelease > sec->fSequenceTime + 0.05f) {
            mLaunchInfo->setStyleSheet("color: #e8a33d;");
            text += " " + tr("Sequence time too short: entry + tilt time + hold time already take %1 s.").arg(tRelease, 0, 'f', 1);
        }
        mLaunchInfo->setText(text);
        if(vEnd < 0.01f && sec->lNodes.size() > 1) {
            mLaunchInfo->setStyleSheet("color: #e8a33d;");
            mLaunchInfo->setText(tr("The train does not roll after the tipping: increase the tilt angle."));
        }
        return;
    }
    float lf = gloParent->mOptions->getLengthFactor();
    QString unit = gloParent->mOptions->getSpeedString().trimmed();
    QString lunit = gloParent->mOptions->getLengthString().trimmed();
    float v0 = st->launchStartSpeed();
    float v1 = sec->lNodes.size() ? sec->lNodes.last().fVel : v0;
    float t = (sec->lNodes.size() - 1)/F_HZ;
    float needed = st->launchLength();
    bool nothing = sec->isLaunch() ? (sec->fVel <= v0) : (sec->fVel >= v0);

    QString text = QString("%1 %2 %3 %4\n%5 s  %8  %6 m/s%7")
            .arg(v0*f, 0, 'f', 1).arg(QChar(0x2192)).arg(v1*f, 0, 'f', 1).arg(unit)
            .arg(t, 0, 'f', 2).arg(sec->fAccel, 0, 'f', 1).arg(QChar(0x00b2)).arg(QChar(0x00b7));
    if(nothing) {
        text += "\n" + (sec->isLaunch() ? tr("Target speed is not above the entry speed - nothing to launch.")
                                         : tr("Target speed is not below the entry speed - nothing to brake."));
    } else if(std::fabs(v1 - sec->fVel) > 0.05f) {
        text += "\n" + tr("Too short: ends at %1 %2. %3 %4 needs %5 %6.")
                .arg(v1*f, 0, 'f', 1).arg(unit).arg(sec->fVel*f, 0, 'f', 1).arg(unit)
                .arg(needed*lf, 0, 'f', 1).arg(lunit);
        mLaunchInfo->setStyleSheet("color: #e8a33d;");
    } else {
        text += "\n" + tr("Target reached after %1 %2.").arg(needed*lf, 0, 'f', 1).arg(lunit);
        mLaunchInfo->setStyleSheet(QString());
    }
    if(nothing) mLaunchInfo->setStyleSheet("color: #e8a33d;");
    mLaunchInfo->setText(text);
}

void trackWidget::launchParamsChanged()
{
    if(phantomChanges) return;
    section* sec = inTrack->trackData->activeSection;
    if(!sec || !sec->isSpeedSection()) return;
    sec->fVel = mLaunchSpeed->value()/gloParent->mOptions->getSpeedFactor();
    sec->fAccel = mLaunchAccel->value()*F_G;
    sec->bFromZero = mLaunchFromZero->isChecked();
    sec->fHoldTime = mLaunchHold->value();
    if(sec->isTilt()) {
        sec->fTiltAngle = mTiltAngle->value();
        sec->fTiltTime = mTiltTime->value();
        sec->fSequenceTime = mSequenceTime->value();
    }
    float len = mLaunchLength->value()/gloParent->mOptions->getLengthFactor();
    if(std::fabs(len - sec->rollFunc->getMaxArgument()) > 1e-4f) sec->rollFunc->setMaxArgument(len);
    inTrack->trackData->updateTrack(sec, 0);
    updateLaunchInfo();
    updateSectionFrame();
    gloParent->updateInfoPanel();
    inTrack->graphWidgetItem->redrawGraphs();
}

void trackWidget::clearSelection()
{
    ui->sectionListWidget->clearSelection();
}

void trackWidget::setNames()
{
    bool oldP = phantomChanges;
    phantomChanges = true;
    for(int i = 1; i < sectionList.size(); ++i) {
        ui->sectionListWidget->topLevelItem(i)->setText(1, sectionList[i]->sectionData->sName);
    }
    phantomChanges = oldP;
}

void trackWidget::writeNames()
{
    bool oldP = phantomChanges;
    phantomChanges = true;
    for(int i = 1; i < sectionList.size(); ++i) {
        sectionList[i]->sectionData->sName = ui->sectionListWidget->topLevelItem(i)->text(1);
    }
    phantomChanges = oldP;
}

void trackWidget::on_sectionListWidget_itemSelectionChanged()
{
    if(!ui->sectionListWidget->selectedItems().size()) {
        selSection = NULL;
        inTrack->trackData->activeSection = NULL;
        inTrack->trackData->hasChanged = true;

        inTrack->graphWidgetItem->curSectionChanged(sectionList[0]);
        inTrack->graphWidgetItem->redrawGraphs();

        ui->deleteButton->setEnabled(false);

        ui->anchorFrame->hide();
        ui->straightFrame->hide();
        ui->curvedFrame->hide();
        ui->advancedFrame->hide();
        ui->sectionFrame->hide();
        ui->optionsFrame->hide();
        mLaunchFrame->hide();
        mDriveFrame->hide();
    } else {
        QTreeWidgetItem* selected = ui->sectionListWidget->selectedItems().at(0);
        int index = getSection(selected);

        bool otherArgument = false;

        if(selSection && selSection->sectionData) {
            otherArgument = selSection->sectionData->bArgument;
        } else if(sectionList[index]->sectionData) {
            otherArgument = sectionList[index]->sectionData->bArgument;
        }

        selSection = sectionList[index];

        if(selSection->sectionData) {
            otherArgument = (otherArgument != selSection->sectionData->bArgument);
        } else {
            otherArgument = false;
        }

        switch(selSection->type) {
        case anchor:
            setupAnchorFrame();
            updateSectionFrame();
            ui->deleteButton->setEnabled(false);
            ui->anchorFrame->show();
            ui->straightFrame->hide();
            ui->curvedFrame->hide();
            ui->advancedFrame->hide();
            ui->sectionFrame->hide();
            ui->optionsFrame->hide();
            break;
        case straight:
            setupStraightFrame();
            updateSectionFrame();
            updateOptionsFrame();
            ui->deleteButton->setEnabled(true);
            ui->anchorFrame->hide();
            ui->straightFrame->show();
            ui->curvedFrame->hide();
            ui->advancedFrame->hide();
            ui->sectionFrame->show();
            ui->optionsFrame->show();
            break;
        case curved:
            setupCurvedFrame();
            updateSectionFrame();
            updateOptionsFrame();
            ui->deleteButton->setEnabled(true);
            ui->anchorFrame->hide();
            ui->straightFrame->hide();
            ui->curvedFrame->show();
            ui->advancedFrame->hide();
            ui->sectionFrame->show();
            ui->optionsFrame->show();
            break;
        case forced:
            setupAdvFrame();
            updateSectionFrame();
            updateOptionsFrame();
            ui->deleteButton->setEnabled(true);
            ui->anchorFrame->hide();
            ui->straightFrame->hide();
            ui->curvedFrame->hide();
            ui->advancedFrame->show();
            ui->sectionFrame->show();
            ui->optionsFrame->show();
            break;
        case geometric:
            setupAdvFrame();
            updateSectionFrame();
            updateOptionsFrame();
            ui->deleteButton->setEnabled(true);
            ui->anchorFrame->hide();
            ui->straightFrame->hide();
            ui->curvedFrame->hide();
            ui->advancedFrame->show();
            ui->sectionFrame->show();
            ui->optionsFrame->show();
            break;
        case bezier:
        case nolimitscsv:
            ui->deleteButton->setEnabled(true);
            ui->anchorFrame->hide();
            ui->straightFrame->hide();
            ui->curvedFrame->hide();
            ui->advancedFrame->hide();
            ui->sectionFrame->hide();
            ui->optionsFrame->hide();
            break;
        }

        {
            bool speedSec = selSection->sectionData && selSection->sectionData->isSpeedSection();
            if(speedSec) {
                ui->straightFrame->hide();
                setupLaunchFrame();
            }
            mLaunchFrame->setVisible(speedSec);
            setupDriveFrame();
        }

        inTrack->trackData->activeSection = selSection->sectionData;
        inTrack->trackData->hasChanged = true;
        gloParent->updateInfoPanel();
        gloParent->sectionChanged();
        inTrack->graphWidgetItem->curSectionChanged(sectionList[index]);

        inTrack->graphWidgetItem->redrawGraphs(otherArgument);
    }


    ui->scrollAreaWidgetContents->adjustSize();
    int height = ui->scrollAreaWidgetContents->height() + 5;
    int maxheight = this->height() - ui->addButton->height() - 100;

    ui->scrollArea->setMaximumHeight(height);
    ui->scrollArea->setMinimumHeight(maxheight > height ? height : maxheight);
    return;
}

int trackWidget::getSection(QTreeWidgetItem *item)
{
    for(int i = 0; i < sectionList.size(); ++i) {
        if(sectionList[i]->listItem == item) return i;
    }
    return -1;
}

void trackWidget::on_deleteButton_released()
{
    QTreeWidgetItem* selected = ui->sectionListWidget->selectedItems().at(0);

    int index = getSection(selected);

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, removeSegment);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }

    inTrack->trackData->removeSection(index-1);
    delete sectionList[index];
    sectionList.removeAt(index);

    gloParent->updateInfoPanel();

    inTrack->graphWidgetItem->redrawGraphs();
    updateSectionIDs();
    on_sectionListWidget_itemSelectionChanged();
    inTrack->graphWidgetItem->selectionChanged();
}

void trackWidget::setupAnchorFrame()
{
    bool oldP = phantomChanges;
    phantomChanges = true;
    mnode* anchor = inTrack->trackData->anchorNode;
    float yaw = inTrack->trackData->startYaw*F_PI/180;
    glm::vec3 temp = anchor->vPosHeart(inTrack->trackData->fHeart);

    ui->xBox->setValue( (-cos(yaw)*temp.z+sin(yaw)*temp.x+inTrack->trackData->startPos.x)  * gloParent->mOptions->getLengthFactor());
    ui->yBox->setValue((temp.y+inTrack->trackData->startPos.y) * gloParent->mOptions->getLengthFactor());
    ui->zBox->setValue((cos(yaw)*temp.x+sin(yaw)*temp.z+inTrack->trackData->startPos.z) * gloParent->mOptions->getLengthFactor());
    ui->rBox->setValue(anchor->fRoll);
    ui->pBox->setValue(anchor->getPitch());
    ui->jBox->setValue(inTrack->trackData->startYaw);
    ui->anchorSpeedBox->setValue(anchor->fVel*gloParent->mOptions->getSpeedFactor());
    ui->anchorSpeedBox->setSuffix(gloParent->mOptions->getSpeedString());
    ui->xBox->setSuffix(gloParent->mOptions->getLengthString());
    ui->yBox->setSuffix(gloParent->mOptions->getLengthString());
    ui->zBox->setSuffix(gloParent->mOptions->getLengthString());
    ui->normalBox->setValue(anchor->forceNormal);
    ui->lateralBox->setValue(anchor->forceLateral);
    ui->pitchChangeBox->setValue(anchor->fPitchFromLast*F_HZ);
    ui->yawChangeBox->setValue(anchor->fYawFromLast*F_HZ);

    inTrack->mUndoHandler->oldAnchorPosX = inTrack->trackData->startPos.x;
    inTrack->mUndoHandler->oldAnchorPosY = inTrack->trackData->startPos.y;
    inTrack->mUndoHandler->oldAnchorPosZ = inTrack->trackData->startPos.z;
    inTrack->mUndoHandler->oldAnchorRoll = inTrack->trackData->anchorNode->fRoll;
    inTrack->mUndoHandler->oldAnchorPitch = inTrack->trackData->startPitch;
    inTrack->mUndoHandler->oldAnchorYaw = inTrack->trackData->startYaw;
    inTrack->mUndoHandler->oldAnchorSpeed = anchor->fVel;
    inTrack->mUndoHandler->oldAnchorNormal = anchor->forceNormal;
    inTrack->mUndoHandler->oldAnchorLateral = anchor->forceLateral;
    inTrack->mUndoHandler->oldAnchorPitchChange = anchor->fPitchFromLast;
    inTrack->mUndoHandler->oldAnchorYawChange = anchor->fYawFromLast;
    phantomChanges = oldP;
}

void trackWidget::setupStraightFrame()
{
    bool oldP = phantomChanges;
    phantomChanges = true;
    ui->straightLengthBox->setValue(selSection->sectionData->fHLength*gloParent->mOptions->getLengthFactor());
    ui->straightLengthBox->setSuffix(gloParent->mOptions->getLengthString());
    ui->straightSpeedBox->setEnabled(!selSection->sectionData->bSpeed);
    ui->straightSpeedCheck->setChecked(!selSection->sectionData->bSpeed);
    ui->straightSpeedBox->setValue(selSection->sectionData->getSpeed()*gloParent->mOptions->getSpeedFactor());
    ui->straightSpeedBox->setSuffix(gloParent->mOptions->getSpeedString());

    inTrack->mUndoHandler->oldSegmentLength = selSection->sectionData->fHLength;
    inTrack->mUndoHandler->oldSpeedState = selSection->sectionData->bSpeed;
    inTrack->mUndoHandler->oldSegmentSpeed = selSection->sectionData->fVel;
    phantomChanges = oldP;
}

void trackWidget::setupCurvedFrame()
{
    bool oldP = phantomChanges;
    phantomChanges = true;
    ui->curvedRadiusBox->setValue(selSection->sectionData->fRadius*gloParent->mOptions->getLengthFactor());
    ui->curvedRadiusBox->setSuffix(gloParent->mOptions->getLengthString());
    ui->curvedAngleBox->setValue(selSection->sectionData->fAngle);
    ui->curvedDirectionBox->setValue(selSection->sectionData->fDirection);
    ui->curvedLeadInBox->setValue(selSection->sectionData->fLeadIn);
    ui->curvedLeadOutBox->setValue(selSection->sectionData->fLeadOut);
    ui->curvedSpeedBox->setEnabled(!selSection->sectionData->bSpeed);
    ui->curvedSpeedCheck->setChecked(!selSection->sectionData->bSpeed);
    ui->curvedSpeedBox->setValue(selSection->sectionData->getSpeed()*gloParent->mOptions->getSpeedFactor());
    ui->curvedSpeedBox->setSuffix(gloParent->mOptions->getSpeedString());

    inTrack->mUndoHandler->oldSegmentLength = selSection->sectionData->fAngle;
    inTrack->mUndoHandler->oldCurveDirection = selSection->sectionData->fDirection;
    inTrack->mUndoHandler->oldCurveLeadIn = selSection->sectionData->fLeadIn;
    inTrack->mUndoHandler->oldCurveLeadOut = selSection->sectionData->fLeadOut;
    inTrack->mUndoHandler->oldCurveRadius = selSection->sectionData->fRadius;
    inTrack->mUndoHandler->oldSpeedState = selSection->sectionData->bSpeed;
    inTrack->mUndoHandler->oldSegmentSpeed = selSection->sectionData->fVel;
    phantomChanges = oldP;
}

void trackWidget::setupAdvFrame()
{
    bool oldP = phantomChanges;
    phantomChanges = true;
    ui->advancedSpeedBox->setEnabled(!selSection->sectionData->bSpeed);
    ui->advancedSpeedCheck->setChecked(!selSection->sectionData->bSpeed);
    ui->advancedSpeedBox->setValue(selSection->sectionData->getSpeed()*gloParent->mOptions->getSpeedFactor());
    ui->advancedSpeedBox->setSuffix(gloParent->mOptions->getSpeedString());
    inTrack->mUndoHandler->oldSpeedState = selSection->sectionData->bSpeed;
    inTrack->mUndoHandler->oldSegmentSpeed = selSection->sectionData->fVel;
    phantomChanges = oldP;
}

void trackWidget::updateSectionFrame()
{
    if(!selSection || selSection->type == anchor) return;
    ui->timeLabel->setText(QString().number((selSection->sectionData->lNodes.size()-1)/F_HZ, 'f', 3).append(" s"));
    ui->lengthLabel->setText(QString().number(selSection->sectionData->length*gloParent->mOptions->getLengthFactor(), 'f', 2).append(" ").append(gloParent->mOptions->getLengthString()));
}

void trackWidget::updateOptionsFrame()
{
    bool oldP = phantomChanges;
    phantomChanges = true;
    ui->argumentBox->setCurrentIndex(selSection->sectionData->bArgument);
    ui->orientationBox->setCurrentIndex(selSection->sectionData->bOrientation);
    if(selSection->sectionData->type == straight) {
        ui->argumentBox->setEnabled(false);
        ui->orientationBox->setEnabled(false);
    } else if(selSection->sectionData->type == curved) {
        ui->argumentBox->setEnabled(false);
        ui->orientationBox->setEnabled(true);
    } else {
        ui->argumentBox->setEnabled(true);
        ui->orientationBox->setEnabled(true);
    }
    phantomChanges = oldP;
}

void trackWidget::on_xBox_valueChanged(double arg1)
{
    if(phantomChanges) return;
    float a = inTrack->trackData->startYaw * F_PI/180.f;
    float b = inTrack->trackData->startPitch * F_PI/180.f;
    float y = inTrack->trackData->anchorNode->fRoll * F_PI/180.f;
    inTrack->trackData->startPos.x = -(cos(a)*sin(b)*cos(y)+sin(a)*sin(y))*inTrack->trackData->fHeart + arg1/gloParent->mOptions->getLengthFactor();

    gloParent->updateInfoPanel();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeAnchorPosX);
        temp->toValue = QVariant(inTrack->trackData->startPos.x);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::on_yBox_valueChanged(double arg1)
{
    if(phantomChanges) return;
    float b = inTrack->trackData->startPitch * F_PI/180.f;
    float y = inTrack->trackData->anchorNode->fRoll * F_PI/180.f;
    inTrack->trackData->startPos.y = (cos(b)*cos(y))*inTrack->trackData->fHeart + arg1/gloParent->mOptions->getLengthFactor();

    inTrack->mMesh->buildMeshes(0);

    inTrack->trackData->hasChanged = true;

    gloParent->updateInfoPanel();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeAnchorPosY);
        temp->toValue = QVariant(inTrack->trackData->startPos.y);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::on_zBox_valueChanged(double arg1)
{
    if(phantomChanges) return;
    float a = inTrack->trackData->startYaw * F_PI/180.f;
    float b = inTrack->trackData->startPitch * F_PI/180.f;
    float y = inTrack->trackData->anchorNode->fRoll * F_PI/180.f;
    inTrack->trackData->startPos.z = (sin(a)*sin(b)*cos(y)-cos(a)*sin(y))*inTrack->trackData->fHeart + arg1/gloParent->mOptions->getLengthFactor();

    gloParent->updateInfoPanel();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeAnchorPosZ);
        temp->toValue = QVariant(inTrack->trackData->startPos.z);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::on_rBox_valueChanged(double arg1)
{
    int arg = arg1-0.0001;
    if(arg/180) {
        arg1 -= (float)((abs(arg/180)+1)/2)*360.f * (arg > 0 ? 1 : -1);
        bool oldP = phantomChanges;
        phantomChanges = true;
        ui->rBox->setValue(arg1);
        phantomChanges = oldP;
    }
    if(phantomChanges) return;
    inTrack->trackData->anchorNode->setRoll(arg1-inTrack->trackData->anchorNode->fRoll);

    undoAction *tempx, *tempy, *tempz;
    if(!inTrack->mUndoHandler->busy) {
        tempx = new undoAction(inTrack, changeAnchorPosX);
        tempx->fromValue = QVariant(inTrack->trackData->startPos.x);

        tempy = new undoAction(inTrack, changeAnchorPosY);
        tempy->fromValue = QVariant(inTrack->trackData->startPos.y);
        tempy->nextAction = tempx;

        tempz = new undoAction(inTrack, changeAnchorPosZ);
        tempz->fromValue = QVariant(inTrack->trackData->startPos.z);
        tempz->nextAction = tempy;
    }

    float a = inTrack->trackData->startYaw * F_PI/180.f;
    float b = inTrack->trackData->startPitch * F_PI/180.f;
    float y = inTrack->trackData->anchorNode->fRoll * F_PI/180.f;
    inTrack->trackData->startPos.x = -(cos(a)*sin(b)*cos(y)+sin(a)*sin(y))*inTrack->trackData->fHeart + ui->xBox->value()/gloParent->mOptions->getLengthFactor();
    inTrack->trackData->startPos.y = (cos(b)*cos(y))*inTrack->trackData->fHeart + ui->yBox->value()/gloParent->mOptions->getLengthFactor();
    inTrack->trackData->startPos.z = (sin(a)*sin(b)*cos(y)-cos(a)*sin(y))*inTrack->trackData->fHeart + ui->zBox->value()/gloParent->mOptions->getLengthFactor();

    updateAnchorGeometrics();

    bool oldP = phantomChanges;
    phantomChanges = true;
    ui->pitchChangeBox->setValue(inTrack->trackData->anchorNode->fPitchFromLast*F_HZ);
    ui->yawChangeBox->setValue(inTrack->trackData->anchorNode->fYawFromLast*F_HZ);
    phantomChanges = oldP;

    inTrack->trackData->updateTrack(0, 0);

    gloParent->updateInfoPanel();


    if(!inTrack->mUndoHandler->busy) {
        tempx->toValue = QVariant(inTrack->trackData->startPos.x);
        tempy->toValue = QVariant(inTrack->trackData->startPos.y);
        tempz->toValue = QVariant(inTrack->trackData->startPos.z);
        undoAction* temp = new undoAction(inTrack, changeAnchorRoll);
        temp->toValue = QVariant(inTrack->trackData->anchorNode->fRoll);
        temp->nextAction = tempz;
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::on_pBox_valueChanged(double arg1)
{
    if(phantomChanges) return;
    undoAction *tempx, *tempy, *tempz;
    if(!inTrack->mUndoHandler->busy) {
        tempx = new undoAction(inTrack, changeAnchorPosX);
        tempx->fromValue = QVariant(inTrack->trackData->startPos.x);

        tempy = new undoAction(inTrack, changeAnchorPosY);
        tempy->fromValue = QVariant(inTrack->trackData->startPos.y);
        tempy->nextAction = tempx;

        tempz = new undoAction(inTrack, changeAnchorPosZ);
        tempz->fromValue = QVariant(inTrack->trackData->startPos.z);
        tempz->nextAction = tempy;
    }

    inTrack->trackData->startPitch = arg1;

    inTrack->trackData->anchorNode->changePitch(arg1-inTrack->trackData->anchorNode->getPitch(), fabs(inTrack->trackData->anchorNode->fRoll) >= 90.f);

    float a = inTrack->trackData->startYaw * F_PI/180.f;
    float b = inTrack->trackData->startPitch * F_PI/180.f;
    float y = inTrack->trackData->anchorNode->fRoll * F_PI/180.f;
    inTrack->trackData->startPos.x = -(cos(a)*sin(b)*cos(y)+sin(a)*sin(y))*inTrack->trackData->fHeart + ui->xBox->value()/gloParent->mOptions->getLengthFactor();
    inTrack->trackData->startPos.y = (cos(b)*cos(y))*inTrack->trackData->fHeart + ui->yBox->value()/gloParent->mOptions->getLengthFactor();
    inTrack->trackData->startPos.z = (sin(a)*sin(b)*cos(y)-cos(a)*sin(y))*inTrack->trackData->fHeart + ui->zBox->value()/gloParent->mOptions->getLengthFactor();

    updateAnchorGeometrics();

    bool oldP = phantomChanges;
    phantomChanges = true;
    ui->pitchChangeBox->setValue(inTrack->trackData->anchorNode->fPitchFromLast*F_HZ);
    ui->yawChangeBox->setValue(inTrack->trackData->anchorNode->fYawFromLast*F_HZ);
    phantomChanges = oldP;

    inTrack->trackData->updateTrack(0, 0);

    gloParent->updateInfoPanel();

    if(!inTrack->mUndoHandler->busy) {
        tempx->toValue = QVariant(inTrack->trackData->startPos.x);
        tempy->toValue = QVariant(inTrack->trackData->startPos.y);
        tempz->toValue = QVariant(inTrack->trackData->startPos.z);

        undoAction* temp = new undoAction(inTrack, changeAnchorPitch);
        temp->toValue = QVariant(arg1);
        temp->nextAction = tempz;
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::on_jBox_valueChanged(double arg1)
{
    int arg = arg1-0.0001;
    if(arg/180) {
        arg1 -= (float)((abs(arg/180)+1)/2)*360.f * (arg > 0 ? 1 : -1);
        bool oldP = phantomChanges;
        phantomChanges = true;
        ui->jBox->setValue(arg1);
        phantomChanges = oldP;
    }
    if(phantomChanges) return;

    undoAction *tempx, *tempy, *tempz;
    if(!inTrack->mUndoHandler->busy) {
        tempx = new undoAction(inTrack, changeAnchorPosX);
        tempx->fromValue = QVariant(inTrack->trackData->startPos.x);

        tempy = new undoAction(inTrack, changeAnchorPosY);
        tempy->fromValue = QVariant(inTrack->trackData->startPos.y);
        tempy->nextAction = tempx;

        tempz = new undoAction(inTrack, changeAnchorPosZ);
        tempz->fromValue = QVariant(inTrack->trackData->startPos.z);
        tempz->nextAction = tempy;
    }

    inTrack->trackData->startYaw = arg1;

    float a = inTrack->trackData->startYaw * F_PI/180.f;
    float b = inTrack->trackData->startPitch * F_PI/180.f;
    float y = inTrack->trackData->anchorNode->fRoll * F_PI/180.f;
    inTrack->trackData->startPos.x = -(cos(a)*sin(b)*cos(y)+sin(a)*sin(y))*inTrack->trackData->fHeart + ui->xBox->value()/gloParent->mOptions->getLengthFactor();
    inTrack->trackData->startPos.y = (cos(b)*cos(y))*inTrack->trackData->fHeart + ui->yBox->value()/gloParent->mOptions->getLengthFactor();
    inTrack->trackData->startPos.z = (sin(a)*sin(b)*cos(y)-cos(a)*sin(y))*inTrack->trackData->fHeart + ui->zBox->value()/gloParent->mOptions->getLengthFactor();

    updateAnchorGeometrics();

    inTrack->trackData->updateTrack(0, 0);

    gloParent->updateInfoPanel();

    if(!inTrack->mUndoHandler->busy) {
        tempx->toValue = QVariant(inTrack->trackData->startPos.x);
        tempy->toValue = QVariant(inTrack->trackData->startPos.y);
        tempz->toValue = QVariant(inTrack->trackData->startPos.z);

        undoAction* temp = new undoAction(inTrack, changeAnchorYaw);
        temp->toValue = QVariant(arg1);
        temp->nextAction = tempz;
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::on_anchorSpeedBox_valueChanged(double arg1)
{
    if(phantomChanges) return;

    inTrack->trackData->anchorNode->fVel = arg1/gloParent->mOptions->getSpeedFactor();
    inTrack->trackData->anchorNode->fEnergy = 0.5*inTrack->trackData->anchorNode->fVel*inTrack->trackData->anchorNode->fVel + F_G*inTrack->trackData->anchorNode->fPosHearty(0.9*inTrack->trackData->fHeart);

    updateAnchorGeometrics();

    bool oldP = phantomChanges;
    phantomChanges = true;
    ui->pitchChangeBox->setValue(inTrack->trackData->anchorNode->fPitchFromLast*F_HZ);
    ui->yawChangeBox->setValue(inTrack->trackData->anchorNode->fYawFromLast*F_HZ);
    phantomChanges = oldP;

    inTrack->trackData->updateTrack(0, 0);

    gloParent->updateInfoPanel();

    inTrack->graphWidgetItem->redrawGraphs();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeAnchorSpeed);
        temp->toValue = QVariant(inTrack->trackData->anchorNode->fVel);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::on_straightSpeedCheck_stateChanged(int arg1)
{
    if(phantomChanges) return;

    ui->straightSpeedBox->setEnabled(arg1);
    inTrack->trackData->activeSection->bSpeed = !arg1;
    inTrack->trackData->updateTrack(inTrack->trackData->activeSection, 0);
    phantomChanges = true;
    ui->straightSpeedBox->setValue(inTrack->trackData->activeSection->getSpeed()*gloParent->mOptions->getSpeedFactor());
    phantomChanges = false;
    gloParent->updateInfoPanel();
    updateSectionFrame();

    inTrack->graphWidgetItem->redrawGraphs();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeSpeedState);
        temp->toValue = QVariant(!arg1);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
    setupDriveFrame();
}

void trackWidget::on_straightSpeedBox_valueChanged(double arg1)
{
    if(phantomChanges) return;

    inTrack->trackData->activeSection->fVel = arg1/gloParent->mOptions->getSpeedFactor();
    inTrack->trackData->updateTrack(inTrack->trackData->activeSection, 0);
    gloParent->updateInfoPanel();
    updateSectionFrame();

    inTrack->graphWidgetItem->redrawGraphs();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeSegmentSpeed);
        temp->toValue = QVariant(inTrack->trackData->activeSection->fVel);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::on_straightLengthBox_valueChanged(double arg1)
{
    if(phantomChanges) return;

    inTrack->trackData->activeSection->rollFunc->setMaxArgument(arg1/gloParent->mOptions->getLengthFactor());
    inTrack->trackData->updateTrack(inTrack->trackData->activeSection, 0);
    if(inTrack->trackData->activeSection->bSpeed) {
        phantomChanges = true;
        ui->straightSpeedBox->setValue(inTrack->trackData->activeSection->getSpeed()*gloParent->mOptions->getSpeedFactor());
        phantomChanges = false;
    }
    gloParent->updateInfoPanel();
    updateSectionFrame();

    inTrack->graphWidgetItem->redrawGraphs();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeSegmentLength);
        temp->toValue = QVariant(arg1/gloParent->mOptions->getLengthFactor());
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::on_curvedSpeedCheck_stateChanged(int arg1)
{
    if(phantomChanges) return;

    ui->curvedSpeedBox->setEnabled(arg1);
    inTrack->trackData->activeSection->bSpeed = !arg1;
    inTrack->trackData->updateTrack(inTrack->trackData->activeSection, 0);
    phantomChanges = true;
    ui->curvedSpeedBox->setValue(inTrack->trackData->activeSection->getSpeed()*gloParent->mOptions->getSpeedFactor());
    phantomChanges = false;
    gloParent->updateInfoPanel();
    updateSectionFrame();

    inTrack->graphWidgetItem->redrawGraphs();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeSpeedState);
        temp->toValue = QVariant(!arg1);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
    setupDriveFrame();
}

void trackWidget::on_curvedSpeedBox_valueChanged(double arg1)
{
    if(phantomChanges) return;

    inTrack->trackData->activeSection->fVel = arg1/gloParent->mOptions->getSpeedFactor();
    inTrack->trackData->updateTrack(inTrack->trackData->activeSection, 0);
    gloParent->updateInfoPanel();
    updateSectionFrame();

    inTrack->graphWidgetItem->redrawGraphs();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeSegmentSpeed);
        temp->toValue = QVariant(inTrack->trackData->activeSection->fVel);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::on_curvedRadiusBox_valueChanged(double arg1)
{
    if(phantomChanges) return;

    inTrack->trackData->activeSection->fRadius = arg1/gloParent->mOptions->getLengthFactor();

    inTrack->trackData->updateTrack(inTrack->trackData->activeSection, 0);
    gloParent->updateInfoPanel();
    updateSectionFrame();

    inTrack->graphWidgetItem->redrawGraphs();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeCurveRadius);
        temp->toValue = QVariant(arg1/gloParent->mOptions->getLengthFactor());
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::on_curvedAngleBox_valueChanged(double arg1)
{
    if(phantomChanges) return;

    inTrack->trackData->activeSection->rollFunc->setMaxArgument(arg1);

    inTrack->trackData->updateTrack(inTrack->trackData->activeSection, 0);
    gloParent->updateInfoPanel();
    updateSectionFrame();

    inTrack->graphWidgetItem->redrawGraphs();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeSegmentLength);
        temp->toValue = QVariant(arg1);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::on_curvedDirectionBox_valueChanged(double arg1)
{
    if(phantomChanges) return;

    inTrack->trackData->activeSection->fDirection = arg1;

    inTrack->trackData->updateTrack(inTrack->trackData->activeSection, 0);
    gloParent->updateInfoPanel();
    updateSectionFrame();

    inTrack->graphWidgetItem->redrawGraphs();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeCurveDirection);
        temp->toValue = QVariant(arg1);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::on_curvedLeadInBox_valueChanged(double arg1)
{
    if(phantomChanges) return;

    if(arg1+inTrack->trackData->activeSection->fLeadOut > inTrack->trackData->activeSection->fAngle) {
        arg1 = inTrack->trackData->activeSection->fAngle - inTrack->trackData->activeSection->fLeadOut;
        bool oldP = phantomChanges;
        phantomChanges = true;
        ui->curvedLeadInBox->setValue(arg1);
        phantomChanges = oldP;
    }

    inTrack->trackData->activeSection->fLeadIn = arg1;

    inTrack->trackData->updateTrack(inTrack->trackData->activeSection, 0);
    gloParent->updateInfoPanel();
    updateSectionFrame();

    inTrack->graphWidgetItem->redrawGraphs();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeCurveLeadIn);
        temp->toValue = QVariant(arg1);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::on_curvedLeadOutBox_valueChanged(double arg1)
{
    if(phantomChanges) return;

    if(arg1+inTrack->trackData->activeSection->fLeadIn > inTrack->trackData->activeSection->fAngle) {
        arg1 = inTrack->trackData->activeSection->fAngle - inTrack->trackData->activeSection->fLeadIn;
        bool oldP = phantomChanges;
        phantomChanges = true;
        ui->curvedLeadOutBox->setValue(arg1);
        phantomChanges = oldP;
    }

    inTrack->trackData->activeSection->fLeadOut = arg1;

    inTrack->trackData->updateTrack(inTrack->trackData->activeSection, 0);
    gloParent->updateInfoPanel();
    updateSectionFrame();

    inTrack->graphWidgetItem->redrawGraphs();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeCurveLeadOut);
        temp->toValue = QVariant(arg1);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::on_advancedSpeedCheck_stateChanged(int arg1)
{
    if(phantomChanges) return;

    ui->advancedSpeedBox->setEnabled(arg1);
    inTrack->trackData->activeSection->bSpeed = !arg1;
    inTrack->trackData->updateTrack(inTrack->trackData->activeSection, 0);
    phantomChanges = true;
    ui->advancedSpeedBox->setValue(inTrack->trackData->activeSection->getSpeed()*gloParent->mOptions->getSpeedFactor());
    phantomChanges = false;
    gloParent->updateInfoPanel();
    updateSectionFrame();

    inTrack->graphWidgetItem->redrawGraphs();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeSpeedState);
        temp->toValue = QVariant(!arg1);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
    setupDriveFrame();
}

void trackWidget::on_advancedSpeedBox_valueChanged(double arg1)
{
    if(phantomChanges) return;

    inTrack->trackData->activeSection->fVel = arg1/gloParent->mOptions->getSpeedFactor();
    inTrack->trackData->updateTrack(inTrack->trackData->activeSection, 0);
    gloParent->updateInfoPanel();
    updateSectionFrame();

    inTrack->graphWidgetItem->redrawGraphs();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeSegmentSpeed);
        temp->toValue = QVariant(inTrack->trackData->activeSection->fVel);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::on_sectionListWidget_customContextMenuRequested(const QPoint &pos)
{
    QMenu *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);

    if(ui->sectionListWidget->itemAt(pos) == NULL) {
        menu->addAction("Add Straight Section", this, SLOT(addStraightSec()));
        menu->addAction("Add Curved Section", this, SLOT(addCurvedSec()));
        menu->addAction("Add Force Section", this, SLOT(addForceSec()));
        menu->addAction("Add Geometric Section", this, SLOT(addGeometricSec()));
        menu->addAction("Add Launch Section", this, SLOT(addLaunchSec()));
        menu->addAction("Add Brake Run", this, SLOT(addBrakeSec()));
        menu->addAction("Add Tilt Track", this, SLOT(addTiltSec()));
    } else {
        menu->addAction("Append Straight Section", this, SLOT(appendStraightSec()));
        menu->addAction("Append Curved Section", this, SLOT(appendCurvedSec()));
        menu->addAction("Append Force Section", this, SLOT(appendForceSec()));
        menu->addAction("Append Geometric Section", this, SLOT(appendGeometricSec()));
        menu->addAction("Append Launch Section", this, SLOT(appendLaunchSec()));
        menu->addAction("Append Brake Run", this, SLOT(appendBrakeSec()));
        menu->addAction("Append Tilt Track", this, SLOT(appendTiltSec()));
        if(selSection != NULL && selSection->type != anchor) {
            menu->addAction("Remove Section", this, SLOT(on_deleteButton_released()));
        }
    }

    menu->popup(ui->sectionListWidget->mapToGlobal(pos));
}

void trackWidget::on_orientationBox_currentIndexChanged(int index)
{
    if(phantomChanges) return;

    inTrack->trackData->activeSection->bOrientation = index;
    inTrack->trackData->updateTrack(inTrack->trackData->activeSection, 0);
    gloParent->updateInfoPanel();
    updateSectionFrame();

    inTrack->graphWidgetItem->redrawGraphs();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeSegmentOrientation);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::on_argumentBox_currentIndexChanged(int index)
{
    if(phantomChanges) return;

    inTrack->trackData->activeSection->bArgument = index;
    inTrack->trackData->updateTrack(inTrack->trackData->activeSection, 0);
    gloParent->updateInfoPanel();
    updateSectionFrame();

    inTrack->graphWidgetItem->curSectionChanged(selSection);
    inTrack->graphWidgetItem->redrawGraphs(true);

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeSegmentArgument);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::on_normalBox_valueChanged(double arg1)
{
    if(phantomChanges) return;

    inTrack->trackData->anchorNode->forceNormal = arg1;

    updateAnchorGeometrics();


    bool oldP = phantomChanges;
    phantomChanges = true;
    ui->pitchChangeBox->setValue(inTrack->trackData->anchorNode->fPitchFromLast*F_HZ);
    ui->yawChangeBox->setValue(inTrack->trackData->anchorNode->fYawFromLast*F_HZ);
    phantomChanges = oldP;

    inTrack->trackData->updateTrack(0, 0);

    gloParent->updateInfoPanel();

    inTrack->graphWidgetItem->redrawGraphs();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeAnchorNormal);
        temp->toValue = QVariant(arg1);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::on_lateralBox_valueChanged(double arg1)
{
    if(phantomChanges) return;

    inTrack->trackData->anchorNode->forceLateral = arg1;

    updateAnchorGeometrics();

    bool oldP = phantomChanges;
    phantomChanges = true;
    ui->pitchChangeBox->setValue(inTrack->trackData->anchorNode->fPitchFromLast*F_HZ);
    ui->yawChangeBox->setValue(inTrack->trackData->anchorNode->fYawFromLast*F_HZ);
    phantomChanges = oldP;

    inTrack->trackData->updateTrack(0, 0);

    gloParent->updateInfoPanel();

    inTrack->graphWidgetItem->redrawGraphs();

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeAnchorLateral);
        temp->toValue = QVariant(arg1);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }
}

void trackWidget::updateAnchorGeometrics()
{
    glm::vec3 forceVec = glm::vec3(0, 1, 0) + inTrack->trackData->anchorNode->forceNormal*inTrack->trackData->anchorNode->vNorm + inTrack->trackData->anchorNode->forceLateral*inTrack->trackData->anchorNode->vLat;

    glm::vec3 pitchVec = (float)cos(inTrack->trackData->anchorNode->fRoll*F_PI/180)*inTrack->trackData->anchorNode->vNorm - (float)sin(inTrack->trackData->anchorNode->fRoll*F_PI/180)*inTrack->trackData->anchorNode->vLat;
    glm::vec3 yawVec = (float)sin(inTrack->trackData->anchorNode->fRoll*F_PI/180)*inTrack->trackData->anchorNode->vNorm + (float)cos(inTrack->trackData->anchorNode->fRoll*F_PI/180)*inTrack->trackData->anchorNode->vLat;

    inTrack->trackData->anchorNode->fPitchFromLast = glm::dot(forceVec, pitchVec)/inTrack->trackData->anchorNode->fVel*1.8/F_PI;
    inTrack->trackData->anchorNode->fYawFromLast = glm::dot(forceVec, yawVec)/inTrack->trackData->anchorNode->fVel*1.8/F_PI;
}

void trackWidget::on_smoothButton_released()
{
    if(!smoothScreen) {
        smoothScreen = new smoothUi(inTrack, gloParent);
        inTrack->trackData->smoother = smoothScreen;
    }

    smoothScreen->updateUi();
    smoothScreen->show();
}

void trackWidget::setSelection(int index)
{
    ui->sectionListWidget->clearSelection();
    ui->sectionListWidget->topLevelItem(index+1)->setSelected(true);
    //selSection = sectionList[index+1];
}

void trackWidget::on_pitchChangeBox_valueChanged(double arg1)
{
    if(phantomChanges) return;
    mnode* anchor = inTrack->trackData->anchorNode;
    if(!inTrack->mUndoHandler->busy) {
        inTrack->mUndoHandler->oldAnchorPitchChange = anchor->fPitchFromLast;
    }
    anchor->fPitchFromLast = arg1/F_HZ;

    float temp = cos(fabs(anchor->getPitch())*F_PI/180.f);
    float forceAngle = sqrt(temp*temp*anchor->fYawFromLast*anchor->fYawFromLast + anchor->fPitchFromLast*anchor->fPitchFromLast);//deltaAngle;
    float dirFromLast = glm::atan(anchor->fYawFromLast, anchor->fPitchFromLast) - TO_RAD(anchor->fRoll);

    glm::vec3 forceVec;
    if(fabs(forceAngle) < std::numeric_limits<float>::epsilon()) {
        forceVec = glm::vec3(0.f, 1.f, 0.f);
    } else {
        forceVec = glm::vec3(0.f, 1.f, 0.f) + (float)((anchor->fVel*anchor->fVel) / (9.80665 * anchor->fVel/forceAngle * 0.18f/F_PI)) * glm::normalize(glm::vec3(glm::rotate(dirFromLast, -anchor->vDir)*glm::vec4(-anchor->vNorm, 0.f)));
    }
    anchor->forceNormal = - glm::dot(forceVec, glm::normalize(anchor->vNorm));
    anchor->forceLateral = - glm::dot(forceVec, glm::normalize(anchor->vLat));

    bool oldP = phantomChanges;
    phantomChanges = true;
    ui->normalBox->setValue(anchor->forceNormal);
    ui->lateralBox->setValue(anchor->forceLateral);
    phantomChanges = oldP;

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeAnchorPitchChange);
        temp->toValue = QVariant(arg1/F_HZ);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }

    inTrack->trackData->updateTrack(0, 0);
}

void trackWidget::on_yawChangeBox_valueChanged(double arg1)
{
    if(phantomChanges) return;
    mnode* anchor = inTrack->trackData->anchorNode;
    if(!inTrack->mUndoHandler->busy) {
        inTrack->mUndoHandler->oldAnchorYawChange = anchor->fYawFromLast;
    }

    anchor->fYawFromLast = arg1/F_HZ;

    float temp = cos(fabs(anchor->getPitch())*F_PI/180.f);
    float forceAngle = sqrt(temp*temp*anchor->fYawFromLast*anchor->fYawFromLast + anchor->fPitchFromLast*anchor->fPitchFromLast);//deltaAngle;
    float dirFromLast = glm::atan(anchor->fYawFromLast, anchor->fPitchFromLast) - TO_RAD(anchor->fRoll);

    glm::vec3 forceVec;
    if(fabs(forceAngle) < std::numeric_limits<float>::epsilon()) {
        forceVec = glm::vec3(0.f, 1.f, 0.f);
    } else {
        forceVec = glm::vec3(0.f, 1.f, 0.f) + (float)((anchor->fVel*anchor->fVel) / (9.80665 * anchor->fVel/forceAngle * 0.18f/F_PI)) * glm::normalize(glm::vec3(glm::rotate(dirFromLast, -anchor->vDir)*glm::vec4(-anchor->vNorm, 0.f)));
    }
    anchor->forceNormal = - glm::dot(forceVec, glm::normalize(anchor->vNorm));
    anchor->forceLateral = - glm::dot(forceVec, glm::normalize(anchor->vLat));

    bool oldP = phantomChanges;
    phantomChanges = true;
    ui->normalBox->setValue(anchor->forceNormal);
    ui->lateralBox->setValue(anchor->forceLateral);
    phantomChanges = oldP;

    if(!inTrack->mUndoHandler->busy) {
        undoAction* temp = new undoAction(inTrack, changeAnchorYawChange);
        temp->toValue = QVariant(arg1/F_HZ);
        inTrack->mUndoHandler->addAction(temp);
        gloParent->setUndoButtons();
    }

    inTrack->trackData->updateTrack(0, 0);
}

void trackWidget::on_sectionListWidget_itemChanged(QTreeWidgetItem *item, int column)
{
    Q_UNUSED(item);
    if(phantomChanges) return;

    if(column == 1) writeNames();
}

void trackWidget::update()
{
    sectionHandler* curSec = selSection;
    ui->sectionListWidget->clearSelection();
    curSec->listItem->setSelected(true);
    inTrack->graphWidgetItem->redrawGraphs();
    updateSectionIDs();
}

void trackWidget::keyPressEvent(QKeyEvent* event) {
    switch(event->key()) {
    case Qt::Key_Delete:
        on_deleteButton_released();
        event->accept();
        break;
    default:
        event->ignore();
        break;
    }
}
