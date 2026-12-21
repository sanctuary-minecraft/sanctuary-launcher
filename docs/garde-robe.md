# Garde-robe du launcher

Dans la barre latérale, ouvrez **Garde-robe** sous **Jouer**. Vérifiez le
pseudo affiché avant de choisir un PNG. Le bouton **Choisir et porter un PNG…**
envoie le fichier choisi dès la validation du sélecteur. Annuler le sélecteur
ne change rien. Pour voir la tenue d’abord, utilisez **Importer…**.
Le bouton **Porter ce skin** valide ensuite le choix. Le même bouton sert à
remettre un skin depuis **Favoris** ou **Historique**. Sélectionner une
vignette, faire tourner le personnage ou toucher une étoile reste une action locale.

## Aperçu 3D depuis la version 0.20.0

Faites glisser le personnage horizontalement pour le tourner à 360° ou
verticalement pour incliner la vue. Un double-clic remet la vue de départ.
Au clavier, utilisez les flèches et la touche Début. L’angle reste le même
quand vous sélectionnez une autre tenue pour les comparer sous le même angle.

**Bras larges** et **Bras fins** affichent le modèle à quatre ou trois pixels.
Le choix reste local. **Porter ce skin** envoie toujours le modèle enregistré
et précise lequel si l’essai diffère. Pour enregistrer une autre variante
d’un PNG moderne, choisissez le modèle dans la barre du haut avant l’import.

**Cape** affiche ou masque la cape équipée sur le profil Minecraft Java. Le
launcher lit la texture du profil ou la récupère sur `textures.minecraft.net`
sans envoyer de jeton. Si elle manque, le libellé **Cape d’essai** identifie
le tissu de démonstration. La cape équipée dans l’inventaire de Sanctuary
reste gérée en jeu. Aucun bouton d’aperçu ne modifie la cape du compte.

Le rendu sur fond transparent utilise des volumes texturés avec un tampon
de profondeur. Il sépare le chapeau, la veste, les manches et le pantalon
de la couche de base. La pose et l’éclairage sont fixes.

## Collection et historique

- Les images sont des copies PNG intégrées à `wardrobe/<uuid>.json` sous le
  dossier de données du launcher. Chaque profil Java a son fichier. La copie
  ne dépend plus de l’emplacement d’origine. Les écritures sont atomiques.
- Le launcher lit le skin du compte Microsoft vérifié et le conserve avant
  un premier changement. Un changement observé lors d’une actualisation du
  compte entre aussi dans l’historique. Les tenues non observées avant
  l’installation peuvent être ajoutées avec leurs PNG.
- L’historique contient une ligne par apparence et modèle de bras, triée par
  dernière utilisation. L’étoile et le nom restent associés au skin quand il
  est remis. La seule consultation ne change pas la date.
- Un PNG mesure 64 × 64 ou 64 × 32 pixels et pèse au maximum 512 Ko.
  La détection des bras fins utilise la transparence des colonnes inutilisées
  des bras du modèle moderne. Si elle ne convient pas, choisir le modèle avant
  d’importer. Les anciens skins sont enregistrés avec les bras larges.
- Une collection illisible est préservée. La taille maximale du fichier de
  collection est de 16 Mio. En cas d’échec de sauvegarde avant envoi, le
  launcher interrompt l’opération.

## Profil Java

L’envoi utilise la session Minecraft déjà vérifiée par le launcher. Le
formulaire multipart de Prism envoie le PNG réencodé et le modèle à Minecraft
Services. Aucune requête au site Sanctuary et aucun changement de cape ne sont
nécessaires. La garde-robe ne conserve aucun jeton. L’envoi est désactivé
pendant la partie. Les aperçus et les favoris restent disponibles.

Le launcher attend le profil correspondant au compte actif et le modèle
demandé. Si la réponse de succès est vide, il relit le profil sans rejouer
l’envoi. En cas de refus, de limitation ou de réponse non confirmée, le PNG
reste disponible dans la collection. Une erreur réseau après un envoi peut
laisser le résultat incertain. Actualiser le compte avant de recommencer.

## Vérification locale

La suite `SanctuaryWardrobe` emploie des PNG synthétiques, des profils
fictifs et un gestionnaire réseau simulé. Elle contrôle notamment le
changement de compte, la persistance, la séparation entre essai et envoi,
les refus, l’ordre de l’historique et l’interface française et anglaise.

```sh
cmake --build build/native --target SanctuaryLauncher SanctuaryWardrobe
QT_QPA_PLATFORM=offscreen ctest --test-dir build/native -R '^SanctuaryWardrobe$' --output-on-failure
```

La validation sur un compte de jeu nécessite un changement réel du profil
Java. Vérifier alors le skin porté après reconnexion et sa visibilité au
prochain lancement. Un test avec réponses simulées ne valide pas cet échange.

### Contrôles du 21 décembre 2026 sur l’aperçu 3D

Compilation locale en Release sur macOS Apple Silicon. Les 26 suites CTest
passent, ainsi que les trois tests du compteur de versions. La suite
`SanctuaryWardrobe` passe aussi avec le style Fusion à une échelle de 200 %.
Elle vérifie les quatre côtés, le retour à l’image initiale après un tour,
la transparence, la largeur des bras, les deux couches, la profondeur de la
cape et le changement de compte pendant le chargement de la texture.

Les captures à 1 000 × 680 montrent un profil fictif. La cape Java et les
réponses réseau sont simulées. Les [tests de la version 0.20.0](https://github.com/sanctuary-minecraft/sanctuary-launcher/actions/runs/50817825601)
ont ensuite réussi sur macOS Apple Silicon, Windows x64 et Linux x64.
Aucun essai en jeu ni changement de skin sur un compte réel.

### Contrôles du 20 décembre 2026 sur la 0.19.0

Compilation locale du launcher 0.19.0 en Release sur macOS Apple Silicon.
Les 26 suites CTest ont réussi par groupes de trois au maximum avec le
module Qt hors écran. La capture de la fenêtre de test à 1 000 × 680 montre
le profil fictif et les six skins générés par la suite. Les trois tests du
compteur de versions passent également. Le sélecteur Qt a été testé en
annulation, en import local et en envoi direct. Les échanges avec Minecraft
sont simulés. Aucun essai en jeu ni changement de skin sur un compte réel.

Les [tests de la version publiée sur GitHub](https://github.com/sanctuary-minecraft/sanctuary-launcher/actions/runs/50685319846)
ont réussi sur les trois plateformes après correction du transfert de focus
au clic sur une étoile et du retour à la ligne du texte sous le profil.
La suite vérifie que le bouton de favori garde le focus et que la fenêtre
reste dans les 1 000 pixels de largeur prévus.
