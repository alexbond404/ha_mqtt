// https://www.home-assistant.io/integrations/sensor.mqtt/

#include "ha_sensor.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ha_base_config.h"


typedef struct ha_sensor_extra_attr_s
{
    char name[HA_VARIABLE_NAME_MAX_SIZE];
    int32_t value;
    SLIST_ENTRY(ha_sensor_extra_attr_s) list_entry;
} ha_sensor_extra_attr_t;

typedef SLIST_HEAD(ha_sensor_extra_attr_list_s, ha_sensor_extra_attr_s) ha_sensor_extra_attr_list_t;

typedef struct
{
    sensor_class_e cls;
    char units[10];
    float value;
    int8_t precision;
    ha_sensor_extra_attr_list_t extra_attrs;
    ha_sensor_extra_attr_t *extra_attrs_tail;
    bool has_extra_attrs;
} ha_sensor_t;


ha_config_handle_t ha_sensor_init(char *name, sensor_class_e cls, float value)
{
    ha_config_handle_t config_base = ha_base_config_init(name, SENSOR);
    ha_sensor_t *config = (ha_sensor_t*)malloc(sizeof(ha_sensor_t));

    config->cls = cls;
    config->units[0] = 0x00;
    config->value = value;
    config->precision = -1;
    SLIST_INIT(&config->extra_attrs);
    config->extra_attrs_tail = NULL;
    config->has_extra_attrs = false;
    config_base->config_spec = config;

    return config_base;
}

void ha_sensor_set_value(ha_config_handle_t ha_config, float value)
{
    ha_sensor_t *config = (ha_sensor_t*)ha_config->config_spec;
    config->value = value;
}

const char* ha_sensor_get_device_class_str(ha_config_handle_t ha_config)
{
    ha_sensor_t *config = (ha_sensor_t*)ha_config->config_spec;
    if (config->cls == SENSOR_NONE)
    {
        return NULL;
    }
    return sensor_class_str[(int)config->cls - 1];
}

void ha_sensor_get_private_fields(ha_config_handle_t ha_config, cJSON *obj)
{
    ha_sensor_t *config = (ha_sensor_t*)ha_config->config_spec;
    if (strlen(config->units))
    {
        cJSON_AddItemToObject(obj, "unit_of_measurement", cJSON_CreateString(config->units));
    }
    if (config->precision >= 0)
    {
        cJSON_AddItemToObject(obj, "suggested_display_precision", cJSON_CreateNumber(config->precision));
    }
    if (config->has_extra_attrs)
    {
        cJSON *attr_template_obj = cJSON_CreateObject();
        ha_sensor_extra_attr_t *entry;
        char tmpl_buf[HA_VALUE_TEMPLATE_MAX_SIZE + HA_NAME_MAX_SIZE + HA_VARIABLE_NAME_MAX_SIZE];
        SLIST_FOREACH(entry, &config->extra_attrs, list_entry)
        {
            snprintf(tmpl_buf, sizeof(tmpl_buf), "{{ value_json.%s_%s }}",
                     ha_base_config_get_device_name_norm_str(ha_config), entry->name);
            cJSON_AddItemToObject(attr_template_obj, entry->name, cJSON_CreateString(tmpl_buf));
        }
        char *attr_tmpl_str = cJSON_PrintUnformatted(attr_template_obj);
        cJSON_AddItemToObject(obj, "json_attributes_template", cJSON_CreateString(attr_tmpl_str));
        free(attr_tmpl_str);
        cJSON_Delete(attr_template_obj);
    }
}

cJSON* ha_sensor_get_value_norm(ha_config_handle_t ha_config)
{
    ha_sensor_t *config = (ha_sensor_t*)ha_config->config_spec;

    return cJSON_CreateNumber(config->value);
}

void ha_sensor_append_value_norm(ha_config_handle_t ha_config, cJSON *obj)
{
    ha_sensor_t *config = (ha_sensor_t*)ha_config->config_spec;
    const char *name_norm = ha_base_config_get_device_name_norm_str(ha_config);
    cJSON_AddItemToObject(obj, name_norm, cJSON_CreateNumber(config->value));

    if (config->has_extra_attrs)
    {
        char field_name[HA_NAME_MAX_SIZE + 1 + HA_VARIABLE_NAME_MAX_SIZE];
        ha_sensor_extra_attr_t *entry;
        SLIST_FOREACH(entry, &config->extra_attrs, list_entry)
        {
            snprintf(field_name, sizeof(field_name), "%s_%s", name_norm, entry->name);
            cJSON_AddItemToObject(obj, field_name, cJSON_CreateNumber(entry->value));
        }
    }
}

bool ha_sensor_set_units_of_measurement(ha_config_handle_t ha_config, char *units)
{
    ha_sensor_t *config = (ha_sensor_t*)ha_config->config_spec;
    if (strlen(units) + 1 <= sizeof(config->units))
    {
        strcpy(config->units, units);
        return true;
    }
    return false;
}

void ha_sensor_set_value_precision(ha_config_handle_t ha_config, int8_t precision)
{
    ha_sensor_t *config = (ha_sensor_t*)ha_config->config_spec;
    config->precision = precision;
}

bool ha_sensor_add_extra_attribute(ha_config_handle_t ha_config, const char *attr_name, int32_t value)
{
    if (!ha_config || ha_config->type != SENSOR || !attr_name)
    {
        return false;
    }
    ha_sensor_t *config = (ha_sensor_t*)ha_config->config_spec;
    ha_sensor_extra_attr_t *entry = (ha_sensor_extra_attr_t*)malloc(sizeof(ha_sensor_extra_attr_t));
    if (!entry)
    {
        return false;
    }
    strncpy(entry->name, attr_name, sizeof(entry->name) - 1);
    entry->name[sizeof(entry->name) - 1] = '\0';
    entry->value = value;
    entry->list_entry.sle_next = NULL;

    if (config->extra_attrs_tail == NULL)
    {
        SLIST_INSERT_HEAD(&config->extra_attrs, entry, list_entry);
    }
    else
    {
        SLIST_INSERT_AFTER(config->extra_attrs_tail, entry, list_entry);
    }
    config->extra_attrs_tail = entry;
    config->has_extra_attrs = true;
    return true;
}

bool ha_sensor_set_extra_attribute(ha_config_handle_t ha_config, const char *attr_name, int32_t value)
{
    if (!ha_config || ha_config->type != SENSOR || !attr_name)
    {
        return false;
    }
    ha_sensor_t *config = (ha_sensor_t*)ha_config->config_spec;
    ha_sensor_extra_attr_t *entry;
    SLIST_FOREACH(entry, &config->extra_attrs, list_entry)
    {
        if (strcmp(entry->name, attr_name) == 0)
        {
            entry->value = value;
            return true;
        }
    }
    return false;
}

bool ha_sensor_has_extra_attributes(ha_config_handle_t ha_config)
{
    if (!ha_config || ha_config->type != SENSOR)
    {
        return false;
    }
    ha_sensor_t *config = (ha_sensor_t*)ha_config->config_spec;
    return config->has_extra_attrs;
}
