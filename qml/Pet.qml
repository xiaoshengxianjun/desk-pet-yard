import QtQuick

Item {
    id: viewport
    clip: true

    Item {
        width: parent.width
        height: parent.height
        transform: Scale {
            origin.x: viewport.width / 2
            xScale: petWindow.facingLeft ? -1 : 1
        }
        Image {
            objectName: "coatAtlas"
            source: petWindow.atlasSource
            width: viewport.width * petWindow.columns
            height: viewport.height * petWindow.rows
            x: -(petWindow.tile % petWindow.columns) * viewport.width
            y: -Math.floor(petWindow.tile / petWindow.columns) * viewport.height
            smooth: true
            cache: false
        }
    }
}
