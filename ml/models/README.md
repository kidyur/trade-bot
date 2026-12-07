# Model directory

Name each CatBoost model `<MODEL\_ID>.cbm`, for example `sber\_v2.cbm`.

`serve\_model.py` loads every `\*.cbm` file from this directory at startup and
selects the model by ID. If the ID is empty, the service uses the ticker as
the ID. Matching is case-insensitive.

Example:

&#x20;   ml/models/SBER.cbm
    ml/models/GAZP.cbm
    ml/models/LKOH.cbm


The model must be a binary classifier whose positive class (label `1`) means
"the next one-minute candle closes up". `serve\_model.py` takes
`predict\_proba(...)\[:, 1]` as `p\_up`.

