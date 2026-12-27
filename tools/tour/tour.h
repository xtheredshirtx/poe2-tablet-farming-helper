// Records the walkthrough video: drives the real app with a drawn pointer and
// sends every frame to ffmpeg. Built only with -DTOUR=ON; see README.md.
#pragma once

#include <QString>

class QQmlApplicationEngine;

// `folder` holds voice/, filters/, setup-1.png, setup-2.png and gets the results.
void recordTour(QQmlApplicationEngine& engine, const QString& folder, const QString& script);
