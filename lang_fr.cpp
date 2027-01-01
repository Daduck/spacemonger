
#include "stdafx.h"
#include "SpaceMonger.h"
#include "lang.h"

static const wchar_t *densitynames[] = {
	L"Très peu de fichiers", L"Peu de fichiers", L"Peu dense", L"Normal", L"Beaucoup de fichiers",
	L"Très dense", L"Densité maximale",
};

static_assert(_countof(densitynames) == CCurrentSettings::DensityCount);

static const wchar_t *colornames[] = {
	L"Arc-en-ciel", L"Couleurs Windows", L"Blanc", L"Gris clair", L"Gris foncé",
	L"Rouge", L"Orange", L"Jaune", L"Vert", L"Turquoise", L"Bleu", L"Violet",
};

static const wchar_t *monthnames[] = {
	L"Janv.", L"Févr.", L"Mars", L"Avril", L"Mai", L"Juin",
	L"Juil.", L"Août", L"Sept.", L"Oct.", L"Nov.", L"Déc.",
};

static const wchar_t *attribnames[] = {
	L"Archive", L"Compressé", L"Dossier", L"Chiffré", L"Caché", L"Hors connexion",
	L"Lecture seule", L"Point d’analyse", L"Clairsemé", L"Système", L"Temporaire",
};

static const wchar_t *uiscalenames[] = {
	L"100 % (par défaut)", L"110 %", L"125 %", L"150 %", L"175 %",
};

Lang LangFr = {
	IDR_TOOLBAR_FR,
	{
		L"Ouvrir", L"Actualiser", L"Vue globale", L"Zoom +", L"Zoom −",
		L"Espace libre", L"Exécuter", L"Supprimer", L"Options", L"À propos"
	},
	L"À propos de SpaceMonger",
	L"CE LOGICIEL EST GRATUIT.",
	L"Vous pouvez distribuer ce logiciel librement. L’auteur décline toute responsabilité"
		L" quant au fonctionnement de ce logiciel gratuit. Aucune garantie, expresse ou"
		L" implicite, n’est accordée.",
	L"Modernisé par : Johnny J. Andersen (Anderki.dk)",
	L"Site &Web du projet",
	L"Signaler un &bogue",
	L"SpaceMonger n'a pas pu ouvrir cette adresse :\n%s",
	L"OK", L"Annuler",
	L"octets", L"Ko", L"Mo", L"Go", L"To", L"Po",
	L"<Espace libre : %d,%d %%>",
	L"Zoom &avant", L"Zoom a&rrière", L"Vue &globale", L"&Exécuter ou ouvrir", L"&Supprimer",
	L"&Ouvrir un lecteur...", L"&Actualiser", L"Afficher l’espace &libre",
	L"%lu,%01lu %%", L"%lu,%01lu %s",
	L"Total", L"Libre", L"Fichiers :", L"Dossiers :", L"Fichiers trouvés :", L"Dossiers trouvés :",
	',', ' ',
	densitynames, colornames, monthnames, attribnames,
	L"Suppression...",
	L"Choisir un lecteur",
	L"Analyse du disque...",
	L"Options de SpaceMonger",
	L"Disposition des fichiers", L"Densité :", L"Axe :", L"Horiz.", L"Égal", L"Vert.",
	L"Couleurs", L"Fichiers", L"Dossiers",
	L"Infobulles", L"Afficher le nom", L"Afficher les détails", L"Délai :", L"ms",
	L"Chemin", L"Nom", L"Petite icône", L"Icône", L"Date/heure", L"Taille", L"Attributs",
	L"Autres options",
	L"Actualiser après suppression", L"Désactiver la suppression",
	L"Zoom animé", L"Mémoriser la position",
	L"Surligner au survol",
	L"Propriétés...",
	L"L'analyse n'a pas pu aboutir (erreur Windows %lu).",
	L"Analyse incomplète : %llu dossiers n'ont pas pu être entièrement analysés (première erreur Windows %lu). Les tailles peuvent être sous-estimées.",
	L"Analyse terminée avec %llu dossiers ignorés. Les tailles peuvent être sous-estimées.",
	L"Ignorés : %llu",
	L"Détails de l'analyse",
	L"%llu dossiers ont été ignorés ; %llu chemins sont affichés.",
	L"Copier les chemins",
	L"Indisponible (estimation)",
	L"Échelle UI :",
	uiscalenames,
	L"Confirmer la suppression", L"Déplacer cet élément vers la Corbeille ?\n\n%s\n\nEspace disque estimé : %s",
	L"Windows n’a pas pu supprimer cet élément.", L"Windows n’a pas pu ouvrir cet élément.",
	L"Windows n’a pas pu afficher les propriétés de cet élément.",
	L"Taille du fichier : ", L"Sur disque (estimation) : ",
};
