import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Ngoma 1.0

Rectangle {
    id: page
    color: Theme.bg
    signal done()

    property bool registering: false

    Rectangle {
        anchors.centerIn: parent
        width: 400
        height: form.implicitHeight + 64
        radius: 20
        color: Theme.surface
        border.color: Theme.hairline

        ColumnLayout {
            id: form
            anchors.fill: parent
            anchors.margins: 32
            spacing: 14

            Label { text: "NGoma"; color: Theme.brand; font.pixelSize: 32; font.bold: true }
            Label { text: page.registering ? "Créer un compte" : "Connexion"; color: Theme.secondary }

            TextField {
                id: nameField
                visible: page.registering
                placeholderText: "Nom complet"
                Layout.fillWidth: true
            }
            TextField {
                id: emailField
                visible: page.registering
                placeholderText: "E-mail"
                inputMethodHints: Qt.ImhEmailCharactersOnly
                Layout.fillWidth: true
            }
            TextField {
                id: phoneField
                visible: page.registering
                placeholderText: "Téléphone (facultatif)"
                inputMethodHints: Qt.ImhDialableCharactersOnly
                Layout.fillWidth: true
            }
            TextField {
                id: idField
                visible: !page.registering
                placeholderText: "Téléphone ou e-mail"
                Layout.fillWidth: true
            }
            TextField {
                id: pwdField
                placeholderText: "Mot de passe"
                echoMode: TextInput.Password
                Layout.fillWidth: true
                onAccepted: submit.clicked()
            }

            Label {
                Layout.fillWidth: true
                visible: Account.error.length > 0
                text: Account.error
                color: Theme.negative
                wrapMode: Text.WordWrap
                font.pixelSize: 12
            }

            Button {
                id: submit
                Layout.fillWidth: true
                Layout.preferredHeight: 46
                text: page.registering ? "S'inscrire" : "Se connecter"
                contentItem: Label { text: submit.text; color: "white"; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 12; color: submit.down ? Theme.brandDark : Theme.brand }
                onClicked: {
                    var ok = page.registering
                        ? Account.signUp(nameField.text, emailField.text, phoneField.text, pwdField.text)
                        : Account.login(idField.text, pwdField.text)
                    if (ok)
                        page.done()
                }
            }
            Button {
                flat: true
                Layout.alignment: Qt.AlignHCenter
                text: page.registering ? "J'ai déjà un compte" : "Créer un compte"
                palette.buttonText: Theme.brand
                onClicked: {
                    Account.clearError()
                    page.registering = !page.registering
                }
            }
            Label {
                Layout.fillWidth: true
                visible: !page.registering
                color: Theme.grey
                font.pixelSize: 12
                wrapMode: Text.WordWrap
                text: "Compte de démonstration : awa.traore@example.com / ngoma123"
            }
        }
    }
}
