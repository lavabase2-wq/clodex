"""Construit dist/Clodex-<version>-x64.msi avec le moteur Windows Installer de Windows (msilib).

Aucun outil à installer : il suffit de Python 3.12 (msilib a été retiré dans Python 3.13).
Lancez build.bat d'abord, puis :  py -3.12 installer\\make_msi.py
"""
import msilib, os, re, sys, tempfile, uuid
from msilib import schema, sequence, add_data, Binary, CAB, Dialog

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = os.path.join(ROOT, 'Clodex.exe')
ICO = os.path.join(ROOT, 'res', 'app.ico')
LICENSE = os.path.join(ROOT, 'LICENSE')
REPO = 'https://github.com/lavabase2-wq/clodex'
UPGRADE_CODE = '{68B04969-75F3-4390-92BF-F8927B131127}'   # ne change jamais : relie toutes les versions

rc = open(os.path.join(ROOT, 'res', 'app.rc'), encoding='utf-8').read()
VERSION = re.search(r'VALUE "ProductVersion", "([\d.]+)"', rc).group(1)
OUT = os.path.join(ROOT, 'dist', f'Clodex-{VERSION}-x64.msi')
if not os.path.exists(EXE):
    sys.exit('Clodex.exe introuvable : lancez build.bat d\'abord.')
os.makedirs(os.path.dirname(OUT), exist_ok=True)
if os.path.exists(OUT):
    os.remove(OUT)

product_code = '{%s}' % str(uuid.uuid4()).upper()   # nouveau à chaque version : mise à jour majeure

# ---- textes : anglais par défaut, français si Windows est en français.
# Chaque texte est une propriété ([T_xxx] dans les fenêtres) ; une action de type 51 la remplace
# par le français au début de l'installation. Pour une autre langue : ajouter une colonne et sa condition.
URL_ISSUES = REPO + '/issues'
T = {
    'Title':        ('Clodex Setup', 'Installation de Clodex'),
    'WelTitle':     ('Install Clodex ' + VERSION, 'Installer Clodex ' + VERSION),
    'WelBody':      ('Clodex makes Claude Code and Codex work together: one agent plans and reviews, '
                     'the other writes the code.\r\n\r\nIt will be installed in Program Files, with a shortcut '
                     'in the Start menu and on the desktop.\r\n\r\nFree software under the MIT license.',
                     "Clodex fait travailler Claude Code et Codex ensemble : un agent planifie et relit, "
                     "l'autre écrit le code.\r\n\r\nIl sera installé dans Program Files, avec un raccourci "
                     "dans le menu Démarrer et sur le bureau.\r\n\r\nLogiciel libre sous licence MIT."),
    'Install':      ('Install', 'Installer'),
    'Cancel':       ('Cancel', 'Annuler'),
    'MaintTitle':   ('Clodex is already installed', 'Clodex est déjà installé'),
    'MaintBody':    ('Do you want to uninstall Clodex? Your conversations (in %APPDATA%\\Clodex) are kept.',
                     'Voulez-vous désinstaller Clodex ? Vos conversations (dans %APPDATA%\\Clodex) sont conservées.'),
    'Remove':       ('Uninstall', 'Désinstaller'),
    'Progress':     ('Installing…', 'Installation en cours…'),
    'CancelAsk':    ('Do you really want to cancel the installation?', "Voulez-vous vraiment annuler l'installation ?"),
    'Yes':          ('Yes', 'Oui'),
    'No':           ('No', 'Non'),
    'Launch':       ('Launch Clodex', 'Lancer Clodex'),
    'Finish':       ('Finish', 'Terminer'),
    'DoneTitle':    ('Clodex is installed', 'Clodex est installé'),
    'DoneBody':     ('On first launch, Clodex checks Claude Code and Codex, installs them if needed and '
                     'opens their sign-in.',
                     'Au premier lancement, Clodex vérifie Claude Code et Codex, les installe si besoin et '
                     'ouvre leur connexion.'),
    'AbortTitle':   ('Installation cancelled', 'Installation annulée'),
    'AbortBody':    ('Clodex was not installed.', "Clodex n'a pas été installé."),
    'FailTitle':    ('Installation failed', "L'installation a échoué"),
    'FailBody':     ('Clodex could not be installed. Run the installer again; if the problem persists, '
                     'report it at ' + URL_ISSUES,
                     "Clodex n'a pas pu être installé. Relancez l'installeur ; si le problème persiste, "
                     'signalez-le sur ' + URL_ISSUES),
    'Newer':        ('A newer version of Clodex is already installed.', 'Une version plus récente de Clodex est déjà installée.'),
}
# Langues françaises (LANGID : langue principale 0x0C, toutes régions).
FRENCH = ' OR '.join(f'UserLanguageID={sub << 10 | 0x0C}' for sub in range(1, 16))
tx = lambda k: f'[T_{k}]'
# Textes accentués : la base est créée directement en page de code 1252 (msi.dll),
# puis remplie comme le ferait msilib.init_database.
import ctypes
_msi = ctypes.windll.msi
_h = ctypes.c_ulong()
assert _msi.MsiOpenDatabaseW(OUT, ctypes.c_wchar_p(3), ctypes.byref(_h)) == 0   # 3 : MSIDBOPEN_CREATE
with tempfile.TemporaryDirectory() as tmp:
    open(os.path.join(tmp, '_ForceCodepage.idt'), 'w').write('\r\n\r\n1252\t_ForceCodepage\r\n')
    assert _msi.MsiDatabaseImportW(_h, tmp, '_ForceCodepage.idt') == 0
assert _msi.MsiDatabaseCommit(_h) == 0
_msi.MsiCloseHandle(_h)
db = msilib.OpenDatabase(OUT, msilib.MSIDBOPEN_TRANSACT)
for t in schema.tables:
    t.create(db)
add_data(db, '_Validation', schema._Validation_records)
add_data(db, 'Property', [('ProductName', 'Clodex'), ('ProductCode', product_code),
                          ('ProductVersion', VERSION), ('Manufacturer', 'Clodex'), ('ProductLanguage', '0')])
si = db.GetSummaryInformation(20)
si.SetProperty(msilib.PID_TEMPLATE, 'x64;0')
si.SetProperty(msilib.PID_TITLE, 'Clodex')
si.SetProperty(msilib.PID_SUBJECT, 'Clodex ' + VERSION)
si.SetProperty(msilib.PID_CODEPAGE, 1252)
si.SetProperty(msilib.PID_AUTHOR, 'Clodex')
si.SetProperty(msilib.PID_REVNUMBER, '{%s}' % str(uuid.uuid4()).upper())   # code du paquet
si.SetProperty(msilib.PID_WORDCOUNT, 2)
si.SetProperty(msilib.PID_PAGECOUNT, 200)
si.Persist()

add_data(db, 'Property', [
    ('UpgradeCode', UPGRADE_CODE), ('ALLUSERS', '1'),
    ('ARPPRODUCTICON', 'clodex.ico'), ('ARPURLINFOABOUT', REPO), ('ARPHELPLINK', REPO),
    ('ARPNOMODIFY', '1'), ('DefaultUIFont', 'DlgFont'), ('LAUNCHAPP', '1'),
    ('SecureCustomProperties', 'OLDERFOUND;NEWERFOUND'),
])
add_data(db, 'Property', [(f'T_{k}', en) for k, (en, fr) in T.items()])
# Mise à jour : une version plus ancienne est retirée ; une plus récente bloque l'installation.
add_data(db, 'Upgrade', [
    (UPGRADE_CODE, None, VERSION, None, 1 | 512, None, 'OLDERFOUND'),   # plus ancienne ou identique : remplacée
    (UPGRADE_CODE, VERSION, None, None, 2, None, 'NEWERFOUND'),         # plus récente : détectée seulement
])
add_data(db, 'LaunchCondition', [('NOT NEWERFOUND', tx('Newer'))])
add_data(db, 'Icon', [('clodex.ico', Binary(ICO))])

for name in ('AdminExecuteSequence', 'AdminUISequence', 'AdvtExecuteSequence', 'InstallExecuteSequence', 'InstallUISequence'):
    add_data(db, name, getattr(sequence, name))
# Retirer l'ancienne version avant d'installer la nouvelle (après InstallValidate).
db.OpenView("UPDATE InstallExecuteSequence SET Sequence=1450 WHERE Action='RemoveExistingProducts'").Execute(None)
# Textes français : posés avant toute fenêtre (et avant LaunchConditions, dans les deux séquences).
add_data(db, 'CustomAction', [(f'SetFr_{k}', 51, f'T_{k}', fr) for k, (en, fr) in T.items()])
add_data(db, 'InstallUISequence', [(f'SetFr_{k}', FRENCH, 10) for k in T])
add_data(db, 'InstallExecuteSequence', [('SetFr_Newer', FRENCH, 10)])

# ---- fichiers
cab = CAB('clodex')
add_data(db, 'Directory', [
    ('ProgramFiles64Folder', 'TARGETDIR', '.'),
    ('ProgramMenuFolder', 'TARGETDIR', '.'),
    ('DesktopFolder', 'TARGETDIR', '.'),
])
root = msilib.Directory(db, cab, None, ROOT, 'TARGETDIR', 'SourceDir')
add_data(db, 'Feature', [('Main', None, 'Clodex', 'Clodex', 1, 1, None, 0)])
class _F:  # objet minimal attendu par Directory.start_component
    id = 'Main'
    def set_current(self): msilib.current_feature = self
_F().set_current()
inst = msilib.Directory(db, cab, root, ROOT, 'INSTALLFOLDER', 'Clodex|Clodex')
db.OpenView("UPDATE Directory SET Directory_Parent='ProgramFiles64Folder' WHERE Directory='INSTALLFOLDER'").Execute(None)
inst.start_component('ClodexExe', flags=256, keyfile='Clodex.exe')   # 256 : composant 64 bits
inst.add_file('Clodex.exe')
inst.start_component('ClodexLicense', flags=256, keyfile='LICENSE.txt')
inst.add_file('LICENSE.txt', src='LICENSE')

# Raccourcis : menu Démarrer et bureau (liés au composant de l'exe).
exe_key = '[#Clodex.exe]'
add_data(db, 'Shortcut', [
    ('StartMenuClodex', 'ProgramMenuFolder', 'Clodex', 'ClodexExe', exe_key, None,
     'Claude Code + Codex', None, 'clodex.ico', 0, None, 'INSTALLFOLDER'),
    ('DesktopClodex', 'DesktopFolder', 'Clodex', 'ClodexExe', exe_key, None,
     'Claude Code + Codex', None, 'clodex.ico', 0, None, 'INSTALLFOLDER'),
])
# Lancer Clodex à la fin (sans attendre) ; 210 = exe installé + asynchrone.
add_data(db, 'CustomAction', [('LaunchApp', 210, 'Clodex.exe', '')])

# ---- interface : accueil, progression, fin, désinstallation
add_data(db, 'CheckBox', [('LAUNCHAPP', '1')])
add_data(db, 'TextStyle', [('DlgFont', 'Segoe UI', 9, None, 0), ('TitleFont', 'Segoe UI', 13, None, 1)])
W, H = 370, 200

def buttons(d):
    d.control('Line', 'Line', 0, H - 38, W, 0, 1, None, None, None, None)

welcome = Dialog(db, 'WelcomeDlg', 50, 50, W, H, 3, tx('Title'), 'Install', 'Install', 'Cancel')
welcome.text('Title', 20, 18, W - 40, 24, 0x30003, '{\\TitleFont}' + tx('WelTitle'))
welcome.text('Body', 20, 50, W - 40, 90, 0x30003, tx('WelBody'))
buttons(welcome)
welcome.pushbutton('Install', W - 160, H - 28, 70, 20, 3, tx('Install'), None).event('EndDialog', 'Return')
welcome.pushbutton('Cancel', W - 82, H - 28, 70, 20, 3, tx('Cancel'), None).event('EndDialog', 'Exit')

maint = Dialog(db, 'MaintDlg', 50, 50, W, H, 3, 'Clodex', 'Remove', 'Remove', 'Cancel')
maint.text('Title', 20, 18, W - 40, 24, 0x30003, '{\\TitleFont}' + tx('MaintTitle'))
maint.text('Body', 20, 50, W - 40, 60, 0x30003, tx('MaintBody'))
buttons(maint)
b = maint.pushbutton('Remove', W - 160, H - 28, 70, 20, 3, tx('Remove'), None)
b.event('Remove', 'ALL', ordering=1)
b.event('EndDialog', 'Return', ordering=2)
maint.pushbutton('Cancel', W - 82, H - 28, 70, 20, 3, tx('Cancel'), None).event('EndDialog', 'Exit')

prog = Dialog(db, 'ProgressDlg', 50, 50, W, H, 1, tx('Title'), 'Cancel', 'Cancel', 'Cancel')
prog.text('Title', 20, 18, W - 40, 24, 0x30003, '{\\TitleFont}' + tx('Progress'))
prog.text('ActionText', 20, 60, W - 40, 16, 3, '').mapping('ActionText', 'Text')
prog.control('Bar', 'ProgressBar', 20, 82, W - 40, 12, 65537, None, tx('Progress'), None, None).mapping('SetProgress', 'Progress')
buttons(prog)
prog.pushbutton('Cancel', W - 82, H - 28, 70, 20, 3, tx('Cancel'), None).event('SpawnDialog', 'CancelDlg')

cancel = Dialog(db, 'CancelDlg', 50, 10, 260, 85, 3, 'Clodex', 'No', 'No', 'No')
cancel.text('Text', 15, 15, 230, 30, 3, tx('CancelAsk'))
cancel.pushbutton('Yes', 60, 55, 60, 18, 3, tx('Yes'), None).event('EndDialog', 'Exit')
cancel.pushbutton('No', 140, 55, 60, 18, 3, tx('No'), None).event('EndDialog', 'Return')

def final(name, title, body, launch=False):
    d = Dialog(db, name, 50, 50, W, H, 3, 'Clodex', 'Finish', 'Finish', 'Finish')
    d.text('Title', 20, 18, W - 40, 24, 0x30003, '{\\TitleFont}' + title)
    d.text('Body', 20, 50, W - 40, 60, 0x30003, body)
    if launch:
        c = d.checkbox('Launch', 20, 115, W - 40, 16, 3, 'LAUNCHAPP', tx('Launch'), None)
        c.condition('Hide', 'Installed')
    buttons(d)
    f = d.pushbutton('Finish', W - 82, H - 28, 70, 20, 3, tx('Finish'), None)
    if launch:
        f.event('DoAction', 'LaunchApp', 'LAUNCHAPP = 1 AND NOT Installed', ordering=1)
    f.event('EndDialog', 'Return', ordering=2)

final('ExitDlg', tx('DoneTitle'), tx('DoneBody'), launch=True)
final('UserExitDlg', tx('AbortTitle'), tx('AbortBody'))
final('FatalErrorDlg', tx('FailTitle'), tx('FailBody'))

add_data(db, 'InstallUISequence', [
    ('WelcomeDlg', 'NOT Installed', 1230), ('MaintDlg', 'Installed AND NOT REMOVE', 1231),
    ('ProgressDlg', None, 1280),
    ('ExitDlg', None, -1), ('UserExitDlg', None, -2), ('FatalErrorDlg', None, -3),
])

cab.commit(db)
db.Commit()
print('OK :', OUT)
