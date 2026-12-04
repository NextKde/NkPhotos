// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls
import Kos.Ui

KosItemDelegate {
    id: root
    objectName: "libraryRow"
    property string symbol: "folder"
    topPadding: 4; bottomPadding: 4
    implicitHeight: Math.max(28, implicitContentHeight + topPadding + bottomPadding)
    palette.highlightedText: AppTheme.accent
    Accessible.name: text
    contentItem: Item {
        implicitHeight: Math.max(16, caption.implicitHeight)
        VectorIcon {
            id: symbol; objectName: "libraryRowIcon"
            anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter
            name: root.symbol; size: 16; color: AppTheme.accent
        }
        Label {
            id: caption; objectName: "libraryRowCaption"
            anchors.left: symbol.right; anchors.leftMargin: 10; anchors.right: parent.right
            anchors.top: parent.top; anchors.bottom: parent.bottom
            verticalAlignment: Text.AlignVCenter
            text: root.text; textFormat: Text.PlainText; elide: Text.ElideRight
            color: root.highlighted ? AppTheme.accent : AppTheme.text; font.pixelSize: 13
            font.weight: root.highlighted ? Font.Medium : Font.Normal
        }
    }
    KosToolTip { target: root; text: root.text; onlyWhenTruncated: true; truncated: caption.truncated }
}
