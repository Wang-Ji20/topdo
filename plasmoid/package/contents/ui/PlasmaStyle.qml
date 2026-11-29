import QtQuick
import org.kde.kirigami as Kirigami

// Style with the Plasma theme's colours and grid unit: the panel's and the badge's.
Style {
    platformText: Kirigami.Theme.textColor
    platformAccent: Kirigami.Theme.highlightColor
    platformLate: Kirigami.Theme.negativeTextColor
    platformSoon: Kirigami.Theme.neutralTextColor
    platformPositive: Kirigami.Theme.positiveTextColor
    platformBackground: Kirigami.Theme.backgroundColor
    unit: Kirigami.Units.gridUnit
}
