pragma ComponentBehavior: Bound

// A badge in the top bar that opens our own frameless panel, with KWin's blur behind it.
// See docs/design/widget.md, "How it is built".
import QtQuick
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.kirigami as Kirigami
import io.github.wangji20.topdo

PlasmoidItem {
    id: root

    // Every file kept in sync; the badge shows the worst of their states.
    readonly property list<Sync> syncs: [sync, ddlSync, timeSync, projectsSync, journalSync, phoneSync]

    // The badge is shown inline in the bar; the panel is our own dialog, not Plasma's popup.
    preferredRepresentation: fullRepresentation

    fullRepresentation: Badge {
        todos: todoModel
        timer: timerModel
        wrapUp: wrapUpModel
        // Trouble with any file shows: a failure before being offline.
        syncState: {
            const states = root.syncs.map(each => each.state);
            return states.includes("failed") ? "failed" : states.includes("offline") ? "offline" : sync.state;
        }
        event: {
            const next = todayModel.next >= 0 ? todayModel.events[todayModel.next] : null;
            return next ? `${Qt.formatTime(next.start, "HH:mm")} ${next.title}` : "";
        }
        onClicked: panel.visible = !panel.visible
    }

    TodoModel {
        id: todoModel
    }

    // Deadlines: ddl.txt beside todo.txt.
    DeadlineModel {
        id: deadlineModel
    }

    // The timer: time.txt beside todo.txt.
    TimerModel {
        id: timerModel

        day: todayModel.shownKey // the today column's bands and TIME section
        // Where the user left a forgotten timer: only from today's blocks, with ActivityWatch.
        activity: todayModel.tracked && todayModel.shownIsToday ? todayModel.activity : null
    }

    // Keeps the todo file, the deadlines, the timer, the outcomes, the journal and the phone's usage in sync with the
    // server in topdo.conf, if there is one.
    Sync {
        id: sync

        path: todoModel.path
    }

    Sync {
        id: ddlSync

        path: deadlineModel.path
    }

    Sync {
        id: timeSync

        path: timerModel.path
    }

    Sync {
        id: projectsSync

        path: projectModel.outcomesPath
    }

    Sync {
        id: journalSync

        journal: true
        path: wrapUpModel.journalDir
    }

    Sync {
        id: phoneSync

        phone: true
        path: todayModel.phoneDir
    }

    // Today's events from the KDE calendar, for the today column and the badge.
    TodayModel {
        id: todayModel

        sessions: timerModel.busy
    }

    // The evening wrap-up: the night, the day it looks back on, and whether that is wrapped up.
    WrapUpModel {
        id: wrapUpModel

        // The panel shows wrap-up's day in the today column too, so its blocks are that day's.
        blocks: todayModel.activity
        phoneBlocks: todayModel.phoneActivity
        events: todayModel.shownEvents
        projects: projectModel.cards.map(card => card.name)
    }

    // The timer on the wrap-up day, which after midnight is yesterday: the today column's good
    // night sums it.
    TimerModel {
        id: nightTimer

        path: timerModel.path
        day: wrapUpModel.day
    }

    // The project column's project, remembered in the widget's settings.
    ProjectModel {
        id: projectModel

        todos: todoModel
        deadlines: deadlineModel
        trackTime: true
    }

    // The widget's global shortcut (its settings, "Keyboard Shortcuts") opens and closes the panel.
    // Plasma would expand its own popup; topdo's panel is its own dialog.
    Connections {
        function onActivated() {
            panel.visible = !panel.visible;
        }

        target: Plasmoid
    }

    PlasmaCore.Dialog {
        id: panel

        function blur() {
            if (visible) {
                WindowEffects.blurBehind(panel, Qt.rect(0, 0, content.width, content.height), Kirigami.Units.gridUnit);
            }
        }

        visualParent: (root.fullRepresentationItem as Badge)?.pillItem ?? null
        location: PlasmaCore.Types.Floating
        type: PlasmaCore.Dialog.PopupMenu
        backgroundHints: PlasmaCore.Dialog.NoBackground
        hideOnWindowDeactivate: !content.pinned
        onWidthChanged: Qt.callLater(blur) // one blur request per resize, not one per side
        onHeightChanged: Qt.callLater(blur)
        // Opened again soon, the panel is as it was left; see Panel.shown().
        onVisibleChanged: {
            if (visible) {
                panel.requestActivate();
                content.shown(Date.now());
            } else {
                content.hidden(Date.now());
            }
            blur();
        }

        mainItem: Panel {
            id: content

            width: implicitWidth
            height: implicitHeight
            todos: todoModel
            project: projectModel
            deadlines: deadlineModel
            timer: timerModel
            day: todayModel
            wrapUp: wrapUpModel
            nightMinutes: nightTimer.dayMinutes
            fullHeight: Plasmoid.containment.availableScreenRect.height - Kirigami.Units.gridUnit * 2
            onCloseRequested: panel.visible = false
        }
    }
}
