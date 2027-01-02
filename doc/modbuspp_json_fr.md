# Format des fichiers JSON pour modbuspp

modbuspp utilise le format JSON (JavaScript Object Notation) pour décrire les maîtres, les serveurs et les routeurs Modbus. Ce format est léger, facile à lire et à écrire, et largement utilisé pour l'échange de données. Il est basé sur une syntaxe simple qui permet de représenter des objets et des tableaux.

Ces fichiers permettent la configuration d'un programme modbuspp, en l'adaptant à l'environnement matériel et aux besoins de l'utilisateur sans avoir à modifier le code source (et donc à recomplier), ou à passer des paramètres en ligne de commande.

Voici les principaux éléments de la syntaxe JSON :

- Les données sont présentées sous forme de paires clé/valeur séparées `:`   
- Les éléments sont séparés par des virgules   
- Les accolades {} désignent les objets  
- Les crochets [] désignent des tableaux  

L'ensemble d'un fichier JSON est un objet, anonyme, donc encadré par des accolades et il contient les objets. Un objet est précédé par une clé, qui est une chaîne de caractères, suivie de deux points `:` et de la valeur associée. Dans modbuspp, les objets sont utilisés pour décrire les :

- maîtres qui sont des objets gérés par la classe `Master` et ses esclaves `Slave`, 
- serveurs qui sont des objets gérés par la classe `Server` et ses esclaves `BufferedSlave`,
- routeurs qui sont des objets gérés par la classe `Router` qui est une extension de la classe `Server`.

Ces trois types d'objets sont des `Device`  qui partagent des propriétés communes.

Chaque objet peut contenir des propriétés qui seront ignorées par modbuspp, mais qui peuvent être utiles pour l'utilisateur. Par exemple, on peut ajouter une propriété `name` pour identifier un maître, un serveur ou un routeur. JSON ne prennant pas en charge les commentaires, on peut utiliser une propriété pour ajouter des informations supplémentaires. Il est d'usage de commencer ces propriétés par un underscore `_` pour indiquer qu'elles sont spécifiques à l'utilisateur et non à modbuspp. Par exemple, on peut ajouter une propriété `_comment` pour ajouter un commentaire explicatif.

A noter que pour comprendre la structure des objets JSON, il est utile de se référer à la documentation de modbuspp, qui décrit les classes et les fonctions associées. Les objets JSON sont utilisés pour configurer ces classes et leurs instances.


Vous pouvez lire ce document dans sa version [en anglais](https://github.com/epsilonrt/libmodbuspp/blob/master/doc/modbuspp_json.md)

## Device

Un Device est un objet JSON qui contient les informations sur un appareil Modbus, il décrit une liaison Modbus, en voilà un exemple:  

```json
{
  "example-device": {
    "mode": "rtu",
    "connection": "/dev/tnt0",
    "settings": "38400E1",
    "debug": true,
    "response-timeout": 500,
    "byte-timeout": 500,
    "rtu": {
      "mode": "rs232"
    },
    "_comment": "Ceci est un exemple simple, mais incomplet, d'un maître Modbus RTU."
  }
}
```
Dans cet exemple, on a un objet JSON qui décrit un device Modbus RTU identifié par la clé `example-device` contenu dans l'objet racine. Il contient plusieurs champs qui décrivent la liaison Modbus, ainsi qu'un objet `rtu` pour les paramètres spécifiques au mode RTU.

Ces champs sont utilisés pour décrire la liaison Modbus d'un maître (Classe `Master`), d'un serveur (Classe `Server`) ou d'un routeur (Classe `Router`). 

Les champs `mode`, `connection`, `settings` sont obligatoires:  

- `mode`: Mode de communication, peut être `rtu` ou `tcp`. Lié à l'énumération `Net`.  
  - `rtu`: pour une liaison série Modbus RTU.  
  - `tcp`: pour une liaison TCP/IP Modbus TCP.
- `connection`: Chemin de la connexion série, adresse IP (v4 ou v6) ou nom d'hôte pour TCP.  Pour un serveur TCP, on peut utiliser `*` pour écouter sur toutes les interfaces ; sous Linux, seuls les clients IPv4 sont alors acceptés : utiliser `::` pour accepter IPv4 et IPv6. Pour une connexion série, c'est généralement un chemin comme `/dev/ttyS1` ou `/dev/ttyUSB0`, `COM1`, etc.  
- `settings`: Paramètres de la connexion série, par exemple `38400E1` pour 38400 bauds, 8 bits de données, parité paire, 1 bit d'arrêt. `O1` correspond à la parité impaire, et `N2` à l'absence de parité avec 2 bits d'arrêt, comme l'exige la norme. `N1`, `E2` et `O2` sont utilisés s'ils sont écrits, pour les appareils qui en ont besoin, mais ne suivent pas la norme. Toute autre valeur est refusée, et le port ne s'ouvre pas s'il ne peut pas utiliser la vitesse. Ce qui n'est pas écrit prend la valeur par défaut de la norme : `19200E1`, et `N` seul signifie `N2`. Numéro de port, sous forme de chaîne, pour TCP.  

La fonction liée à ces 3 champs est `Device::setBackend()`

Les autres champs sont optionnels, voici leur description :  

- `debug`: Si `true`, active le mode débogage pour afficher les requêtes et réponses Modbus. La fonction liée est `Device::setDebug()`.  
- `response-timeout`: Délai d'attente pour la réponse en millisecondes. La fonction liée est `Device::setResponseTimeout()`.  
- `byte-timeout`: Délai d'attente pour chaque octet reçu en millisecondes. La fonction liée est `Device::setByteTimeout()`.
- `indication-timeout`: Serveur ou routeur seulement : durée maximale sans requête en millisecondes, sans limite par défaut. Un client TCP silencieux plus longtemps est déconnecté. La fonction liée est `Device::setIndicationTimeout()`.
- `rtu`: Objet pour les paramètres spécifiques au mode RTU.
  - `mode`: Mode de la ligne série, peut être `rs485` ou `rs232`. Avec `rs485`, le pilote du port change lui-même le sens de la ligne, avec son signal RTS. Seuls certains ports ont ce mode, sous Linux : l'UART d'un Raspberry Pi, par exemple. Sinon, un avertissement est donné et le port est utilisé quand même : la plupart des adaptateurs USB-RS485 n'en ont pas besoin. La fonction liée est `RtuLayer::setSerialMode()`.
  - `rts`: État de la ligne RTS, peut être `up` ou `down` ou `none`, par défaut `none`. La fonction liée est `RtuLayer::setRts()`.  
  - `rts-gpio`: Ligne d'un circuit GPIO utilisée à la place du signal RTS du port, pour les circuits RS485 dont le sens est donné par une broche de la carte. `"7"` est la ligne 7 de `/dev/gpiochip0`, `"1:7"` celle de `/dev/gpiochip1` ; la commande `gpioinfo` donne ces numéros. Il faut Linux 5.10 au moins, et un utilisateur membre du groupe de `/dev/gpiochip*`. `rts` est alors obligatoire : avec `down`, la ligne est à l'état haut pendant l'émission, comme le demandent la plupart des circuits, et avec `up` elle est à l'état bas pendant l'émission. Le port ne s'ouvre pas si la ligne est inutilisable. La fonction liée est `RtuLayer::setRtsGpio()`.
  - `rts-delay`: Délai en **microsecondes** pour la ligne RTS, par défaut la durée d'un caractère. La fonction liée est `RtuLayer::setRtsDelay()`.  
- `recovery-link`: active la reconnexion automatique en cas de perte de liaison. Un maître répète alors sa requête jusqu'à ce qu'elle réussisse : ses fonctions ne rendent pas la main tant que la liaison est perdue. La fonction liée est `Device::setRecoveryLink()`.  
- `max-clients`: Serveur ou routeur en TCP seulement : nombre maximal de clients connectés en même temps, de 1 à 60, 8 par défaut. La fonction liée est `Server::setMaxClients()`.  
- `max-slave-quirk`: Si `true`, accepte les adresses d'esclave 248 à 255, réservées par la norme Modbus. Dans un routeur, il le faut pour le routeur et pour le maître de cet esclave. La fonction liée est `Device::enableQuirks()` avec `QuirkMaxSlave`.
- `broadcast-reply-quirk`: Si `true`, un maître attend une réponse à une requête d'écriture à l'adresse 0, pour les appareils qui en envoient une malgré la norme. La fonction liée est `Device::enableQuirks()` avec `QuirkReplyToBroadcast`.

## Master

Un maître est un Device qui envoie des requêtes Modbus à un ou plusieurs esclaves de la classe `Slave`, le programme pourra donc effectuer toutes les opérations inhérantes à cette classe : lire et écrire des registres, des entrées, des bobines, etc. Voici un exemple de maître Modbus RTU avec plusieurs esclaves :  

```json
{
  "modbuspp-master": {
    "name": "rs485",
    "mode": "rtu",
    "connection": "/dev/ttyS1",
    "settings": "38400E1",
    "debug": true,
    "response-timeout": 500,
    "byte-timeout": 500,
    "rtu": {
      "mode": "rs485",
      "rts": "down"
    },
    "slaves": [
      {
        "id": 32
      },
      {
        "id": 33
      },
      {
        "id": 34,
        "pdu-adressing": true
      },
      {
        "id": 35
      }
    ]
  }
}
```

Dans cet exemple, le maître est configuré pour communiquer avec quatre esclaves ayant les identifiants 32, 33, 34 et 35. La fonction liée à ces champs est `Master::addSlave()`.

Chaque objet dans le tableau `slaves` représente un esclave Modbus qui est identifié par son `id` (entre 1 et 247). Il est possible d'ajouter une propriété `pdu-adressing` pour spécifier le mode d'adressage PDU (adressage données commençant à 0) . La fonction liée est `Slave::setPduAddressing()`.

Un maître n'a rien d'autre à configurer que la liaison Modbus, et la liste des esclaves avec lesquels il communique. Il n'a rien d'autres à connaitre que l'identifiant de chaque esclave, et éventuellement le mode d'adressage PDU. Il n'y a pas de configuration pour les tables de données, car un maître ne gère pas les données, il se contente de les lire ou de les écrire dans les esclaves.

## Server

Un serveur est un Device qui reçoit des requêtes Modbus d'un maître auquel il est connecté. Un serveur implémente un ou plusieurs esclaves de la classe `BufferedSlave`, qui eux-même implémentent les tables de données Modbus: registres d'entrée (`input-register`), registres de maintien (`holding-register`), bobines (`coil`) et entrées discrètes (`discrete-input`). 

La classe `Server` associée à la classe `BufferedSlave` permet donc de réaliser des esclaves Modbus implémentés sous forme de logiciels, qui peuvent être configurés par un fichier JSON.

Voici un exemple de serveur Modbus TCP avec un esclave :  

```json
{
  "modbuspp-server": {
    "mode": "tcp",
    "connection": "localhost",
    "settings": "1502",
    "debug": true,
    "recovery-link": true,
    "response-timeout": 500,
    "byte-timeout": 500,
    "slaves": [
      {
        "id": 10,
        "blocks": [
          {
            "table": "holding-register",
            "quantity": 4,
            "data-type": "float",
            "starting-address": 1,
            "endian" : "cdab",
            "values" : [1.5,-3.14,5.23e12,1.63e-6]
          },
          {
            "table": "input-register",
            "quantity": 2,
            "values" : [101,"0x100"]
          },
          {
            "table": "coil",
            "quantity": 12,
            "values" : ["0x5A",true,1,false,0]
          },          
          {
            "table": "discrete-input",
            "quantity": 4,
            "values" : [0,0,1,1]
          }
        ]
      }
    ]  
  }
}
```

La première partie du fichier reprend les champs décrits dans Device. Ces paramètres sont suivis par un tableau `slaves` qui contient les esclaves implémentés par le serveur. Ici, nous en voyons un seul avec l'identifiant `10`. Celui-ci est configuré pour implémenter quatre tables de données : `holding-register`, `input-register`, `coil` et `discrete-input`. Ces tables sont décrites par des objets dans le tableau `blocks`, chacun ayant les champs suivants :  

- `table`: Le type de données de la table, qui peut être `holding-register`, `input-register`, `coil` ou `discrete-input`. **Ce champ est obligatoire pour toutes les tables**. 
- `quantity`: Le nombre d'éléments dans la table, c'est-à-dire le nombre de valeurs du type `data-type`, de bobines ou d'entrées discrètes. **Ce champ est obligatoire pour toutes les tables**.  
- `starting-address`: L'adresse du premier élément de la table. Si non spécifié, l'adresse de départ est 1 (0 si l'esclave est en mode PDU). 
- `data-type`: Le type de données pour les registres, peut être `uint16`, `uint32`, `uint64`, `int16`, `int32`, `int64`, `float`, `double` et `longdouble`. C'est la classe modèle `Data` qui gère ces types de données. A noter que ces types stockent uniquement des valeurs numériques dont la taille minimale est de 2 octets. Par défaut, le type de données est `uint16`.  
- `endian`: L'endianness des données pour les registres, peut être `abcd`, `cdab`, `badc` et `dcba`. La valeur par défaut est `abcd`.  La fonction liée est `Data::setEndianness()`.  
- `values`: Un tableau de valeurs initiales pour la table. Pour les tables `holding-register` et `input-register`, ce sont des entiers, ou des flottants si `data-type` est un type flottant. Une valeur hexadécimale doit être une chaîne (ex: `"0x5A"`). Pour les tables `coil` et `discrete-input`, ce sont des booléens (`true` ou `false`), des entiers (`0` ou `1`), ou des chaînes qui donnent chacune 8 bits, en commençant par le poids faible (ex: `"0x5A"`).  
- `values-address`: L'adresse du premier élément de `values`. Si non spécifié, c'est celle du premier élément de la table.  

Chaque bloc doit avoir au moins les champs `table` et `quantity`. Les autres champs sont optionnels.

La description des esclaves implémentés est bien plus complète que pour un maître, car un serveur peut implémenter plusieurs tables de données. La fonction liée à ces champs est `Server::addSlave()` pour ajouter un esclave, et `BufferedSlave::setBlock()` pour ajouter une table de données à un esclave.

## Router

Un routeur est un Device qui permet d'implémenter plusieurs maîtres reliés à un serveur qui attend les requêtes des maîtres "extérieurs" et aiguille les requêtes vers le bons maître en fonction de l'identifiant de l'esclave demandé. Il est donc possible d'avoir un routeur Modbus TCP ou RTU qui communique avec plusieurs maîtres qui peuvent être en mode RTU ou TCP.

Un routeur dispose au moins de 2 connexions : une connexion vers l'extérieur sur laquelle le routeur écoute les requêtes des maîtres (équivalent au port WAN des routeurs TCP), et une connexion vers l'intérieur sur laquelle il communique comme un maître avec un ou plusieurs esclaves (équivalent au port LAN des routeurs TCP).  On peut y ajouter d'autres connexions intérieures.

Le routeur doit savoir quels sont les esclaves qui lui sont connectés : il ne répond pas aux requêtes destinées aux autres. Il n'a pas besoin de connaître leurs registres, entrées, bobines et entrées discrètes : il transmet les requêtes telles quelles.

Voici un exemple de routeur Modbus qui dispose de trois connexions : une connexion TCP vers l'extérieur, et deux connexions série vers l'intérieur:  

```json
{
  "modbuspp-router": {
    "mode": "tcp",
    "connection": "localhost",
    "settings": "1502",
    "recovery-link": true,
    "debug": true,
    "response-timeout": 500,
    "byte-timeout": 500,
    "masters": [
      {
        "name": "rs485",
        "mode": "rtu",
        "connection": "/dev/ttyS1",
        "settings": "38400E1",
        "debug": true,
        "response-timeout": 500,
        "byte-timeout": 500,
        "rtu": {
          "mode": "rs485",
          "rts": "down"
        },
        "slaves": [
          {
            "id": 33,
            "blocks": [
              {
                "table": "input-register",
                "quantity": 6
              },
              {
                "table": "holding-register",
                "quantity": 8
              }
            ]
          }
        ]
      },
      {
        "name": "virtual-clock",
        "mode": "rtu",
        "connection": "/dev/tnt0",
        "settings": "38400E1",
        "debug": true,
        "response-timeout": 3000,
        "byte-timeout": 500,
        "slaves": [
          {
            "id": 10,
            "blocks": [
              {
                "table": "input-register",
                "quantity": 8
              },
              {
                "table": "holding-register",
                "quantity": 2
              },
              {
                "table": "coil",
                "quantity": 1
              }
            ]
          }
        ]
      }
    ]
  }
}
```

La première partie du fichier reprend les champs décrits dans Device et correspond à la configuration de la connexion vers l'extérieur.  
Viens ensuite un tableau `masters` qui contient connexions vers l'intérieur, chaque objet dans le tableau représente un maître Modbus qui est identifié par son `name` (chaîne de caractères). **Le champs `name` est obligatoire pour identifier chaque maître**.

Chaque objet dans le tableau `masters` contient une description de la connexion vers l'intérieur (syntaxe identique à celle d'un Device), ainsi qu'un tableau `slaves` qui contient les esclaves connectés à ce maître. Chaque esclave est décrit par un objet dans le tableau `slaves` avec une syntaxe identique à celle d'un serveur.

Pour un esclave d'un maître, le tableau `blocks` n'est pas utilisé et peut être omis : le routeur transmet les requêtes telles quelles, et c'est l'esclave qui refuse les adresses qu'il n'a pas.

## Erreurs

Un fichier qui contient une erreur est refusé : le constructeur, ou `setConfig()`, lève une exception `std::invalid_argument`, dont le message donne l'emplacement de l'erreur. Par exemple, pour `"table": "holding-registers"` dans le premier bloc du premier esclave :

```
server.json: slaves[0]: blocks[0]: invalid value "holding-registers" for "table", expected: discrete-input, coil, input-register, holding-register
```

Sont des erreurs :

- un champ obligatoire absent, ou l'absence de l'objet dont le nom est donné au programme,
- un nom inconnu (ils sont en minuscules), ou une valeur d'un autre type,
- une valeur que son type ne peut pas contenir, comme `70000` ou `1.5` pour un `uint16`,
- plus de valeurs que d'éléments dans le bloc.

Ce qui suit est accepté, mais donne un avertissement (voir `setTraceHandler()`), sur la sortie d'erreur par défaut :

- un champ inconnu de modbuspp : il est ignoré. Il n'y a pas d'avertissement pour `name`, ni pour les champs qui commencent par un tiret bas `_`,
- un esclave déclaré dans deux maîtres d'un routeur : seul le dernier est utilisé.

```
WARNING server.json: slaves[0]: unknown key "block", ignored
```

## Nom de l'objet

Le programme donne le nom de l'objet à utiliser, `modbuspp-server` par exemple. Ce nom peut être omis si le fichier ne décrit qu'un objet. S'il en décrit plusieurs, le message d'erreur donne leurs noms.

Un programme peut aussi donner le texte lui-même au lieu d'un fichier, avec `Device::setConfigFromText()`.
